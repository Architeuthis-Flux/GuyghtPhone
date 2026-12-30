// The desktop on the panel (desk/README.md): an X screen shown through Hubba in place of a
// pattern, and the computer's mouse and keys handed on to it. Only on this board:
// ../src/main.cpp knows nothing of it but one hook in host_command (HUBBA_HOST_HOOK).
//
// Everything is a file in /run/hubba (HUBBA_RUN names another folder, for check_desk):
//   desk             while this file exists the panel shows the X screen. Its text, if it has
//                    any, is "<level> <left|right> <contrast> <fps>": the brightness budget, which
//                    edge of the panel is the top of the picture (px::turn: the patterns' too), the
//                    mid-tones in percent (100, or none: as they are; less lifts them), and the
//                    most pictures a second the screen is shown at (60, or none)
//   x/Xvfb_screen0   the X server's own picture (Xvfb -fbdir /run/hubba/x): 135 wide, 160 tall
//   say              lines for Hubba from programs on the board: "next", "osd j" (a key of
//                    the on-screen menu: j k J K l L h), "boot over", "name=value" as
//                    tools/knob.py sends them, "name=+" or "name=-" (one step, as an arrow
//                    key at the menu), "re-init panel", "reboot" (the board), "list" (every setting, as knob.py
//                    lists them, into the file `knobs`), "glow list", or "fit ..." (a line
//                    for fit.h's fit_say: "fit zero", "fit learn", "fit glow spot=+"). Written whole (write a temporary, rename it)
//   fit              the magnet fit's levers, a line each as fit.h's fit_say takes them
//                    ("present=0.05"): read whenever the file is a new one, so they hold
//                    through a restart of Hubba
//   knobs            every setting, as tools/knob.py lists them: written when `say` has "list"
//   input            a datagram socket, the input daemon's (desk/deskd.py): it gets what
//                    follows "hid " in a line from the computer, and the magnet's place
//                    sixty times a second, "f X Y Z OK ERROR PX PY HEIGHT" (mm, the fit's
//                    frame and its own error bar; then where that is on the picture, pixels,
//                    and how high over the glass, mm: fit.h), which desk/probe.py makes a mouse of
//   magnet           the same, while there is a fit, for any other program, as a file written
//                    whole: "X Y Z OK ERROR PX PY HEIGHT MX MY MZ STRENGTH LX LY" (LX LY: the lean as the picture has it; MX MY MZ: the
//                    moment's direction, the probe's lean)
//   shown            when the last picture of the screen was on the panel: nanoseconds of the
//                    board's monotonic clock, twenty digits (desk/latency.py measures by it)
//   glow, track      the probe's light's levers and the tracking's, "name=value # the values it can take" a line: written when `say` has "glow list", "track list"
// From the computer (0x03, the line, a newline, as tools/knob.py): "hid ..." (tools/desk.py),
// "desk on", "desk off".
//
// The screen is the size of Hubba's picture, 135 x 160 in this build (HUBBA_UPRIGHT), and
// is copied straight into fb: the patterns, the on-screen menu and the desktop are all the
// same way up, and the PANEL order items place them on the chips alike.
//
// Brightness. A desktop lights the whole panel, which a supply that is fine for life at
// level 8192 may not hold (HANDOFF.md, 2026-12-11). So the screen's white is as bright as
// `level` 4096 with the gain low would make it, or as the first word of the `desk` file says:
// the budget, which is the Settings app's Brightness. Until 2026-12-13 the frame was made at the
// menu's own level and the picture's values scaled down to the budget. Kevin: "brightness should
// actually control the panel brightness". So while the desktop shows, the frame is made at a
// level of the desktop's own (desk_level(), which main.cpp asks at every frame): the budget,
// times as much as the probe's light may be brighter than the screen (its "boost"), and the
// picture is scaled down only by that boost. Brightness is then the panel's brightness, light
// and all, as far as the chips' sixteen bits go at the gain that is set: the budget may be more
// than the menu's own level makes (for an afternoon it was held to that; Kevin, 2026-12-13: "it
// should go higher than that"), and where budget times boost is past the chips' range the boost
// is what gives. The menu's settings themselves are never touched, so nothing here can be saved
// over them, and Hubba's own patterns show at them as ever.
//
// The board's start. Hubba has the panel some twenty seconds before the desktop is there. In
// that time, if desk/boot.bin is there (desk/art.py makes it), the panel shows the start's own
// log in small white letters and, over it, the Jumperless mark, as wide as the start has got
// ("the board's start", below), in place of a pattern at the saved brightness, and no brighter
// than level 4096 at low gain. Only in the board's first minute, or with HUBBA_BOOT naming the
// file (the checks; HUBBA_BOOT_LOG then names a command whose lines are the log).
#include <signal.h>
#include <spawn.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <array>
#include "boot_font.h"
extern char **environ; // (for the log's follower, which is started with this program's own)

namespace desk {
constexpr int SW = px::W, SH = px::H; // the X screen: the picture's size, 135 wide and 160 tall
constexpr int LEVEL = 4096;           // the budget when the `desk` file names none

inline std::string run() {
  const char *dir = getenv("HUBBA_RUN");
  return dir ? dir : "/run/hubba";
}
static std::atomic<bool> on{false};        // the panel shows the screen (pattern is USB_VIDEO)
static std::atomic<int> budget{LEVEL};     // as the menu's level, with the gain low
static std::atomic<int> pictures{0};       // of the screen, shown since the last report (the status says them: what `fps` really came to)
static std::atomic<int> fps{60};           // the most pictures a second the screen is shown at (the `desk` file's fourth word): each is 12 ms of the frames' thread
static std::atomic<int> contrast{100};     // the picture's mid-tones, in percent: less lifts them, more darkens them (the `desk` file's third word)
static const uint8_t *pixels;              // Xvfb's picture: SW x SH, four bytes a pixel (blue, green, red, nothing). Guarded by frame_lock
static void *mapped;
static size_t mapped_bytes;
static ino_t mapped_file;
static char trouble[160];

// How many times the default LED current the settings make: the level, three times with the
// gain high, and more with the fine gain up.
// ponytail: the fine gain's steps are a guess (each taken as half again), erring bright, so
// the picture errs dim. Measure the supply's current against the fine gain to do better.
static bool turned_right() { // (a change of it means every pixel goes to the chips again)
#ifdef HUBBA_UPRIGHT
  return px::turn;
#else
  return false;
#endif
}
static double gain_now() { return (reg2 & 0x0400 ? 3.0 : 1.0) * (1.0 + (reg2 >> 6 & 7) * 0.5); }
static double brightness_now() { return level * gain_now(); } // (the menu's own)
static std::atomic<int> white{0}; // the level the desktop's frames are made with (dim_changed(); 0: none reckoned yet)
// A picture value v is shown as (the frame's level) * (v/255)^gamma, so to show it at a share of that v is scaled by the gamma-th root of the share.
static uint8_t dim[256];
// The probe's light may be brighter than anything on the screen (the light's lever "boost", fit.cpp: 1, as bright as
// the screen's white; 3, three times that; never more than the panel itself is set to). Kevin, 2026-12-13: "we have a lot
// of brightness overhead so we can make things pop ... the probe can brighten way above everything else". It is a spot,
// not a screenful: what it adds to the supply's load is small. over[] is dim[] for the light's own colours.
static uint8_t over[256];
static double boosted = 1;
constexpr int BOOT_ROOM = 4096; // (BOOT_LEVEL, further down, is the same figure: said here because the table is made here)
static bool booting_now();
static double dimmed = -1, curved = 1; // the scale and the curve dim[] was made for (-1: the next look draws whatever it finds)
// The knob (the slide pot on P1.19, analog input 0; Kevin, 2026-12-20: "let's get the brightness knob working"). With
// the desktop showing it is the brightness. Until 2026-12-26 it only came DOWN from the budget (Settings' level), to
// a thirtieth of it. Kevin that night: "I can turn the brightness up to 800%, why can't the knob set it that bright.
// the setting should follow the knob unless I override it in the menu". So the knob is the Brightness itself, over
// all of Settings' list (KNOB_LEAST to KNOB_MOST, even to the eye along its travel), and of the two the one moved
// last has the say: the knob once it is turned; the setting (the `desk` file's level when that changes, or "level N"
// in the `say` file) from then until the knob is next turned. AT A START THE KNOB HAS IT (Kevin, 2026-12-30: "on
// boot we should always take the brightness from the knob"), from the moment its reading has come to rest
// (KNOB_SETTLES_MS); what the desktop's `desk` file says when Hubba first reads it is the desktop starting, not a
// setting changed, and does not take the say back. (Until then the setting had it at a start, so that Hubba starting
// with the knob at its top did not go to 800 % by itself: his supply sags, and a whole white screen draws eight
// times what 100 % does. The desktop keeps most of the screen dark; a knob left at its top is now 800 % from the start.)
// With no pot found (main.cpp's test of the pin), or the menu's "pot sets" given to something other
// than the pattern's own knob, the setting.
// That test is one noisy reading against another (board/Arduino.h), and says "no pot" now and then with one there:
// a pot is gone only when none has been found for KNOB_GONE_MS; until then it is where it last was.
// ponytail: "moved" is main.cpp's (a reading more than its slack, 40 of 4095, from the one it holds). The steadied
// reading's scatter is a fifth of that; if it ever takes the say with nobody at the knob, widen it here.
constexpr int KNOB_LEAST = 1024, KNOB_MOST = 196608; // desk/settings.py: LEVELS' first and last (4 % and 800 %)
constexpr uint32_t KNOB_GONE_MS = 3000;
// For the first KNOB_SETTLES_MS of Hubba's run nothing the knob's reading does is a turn: its steadied reading begins
// as the mean of a quarter of a second (41 of 4095 of scatter, main.cpp's slack) and comes to rest over twice its
// four seconds, and that drift would be "moved": Hubba started under a running desktop (no start-up pictures in
// between) would hand the knob the say with nobody at it.
constexpr uint32_t KNOB_SETTLES_MS = 8000;
static std::atomic<int> setting_given{0}; // counts the times the setting was given anew: each takes the say from the knob
static std::atomic<int> room_is{0};       // the screen's white now, as the menu's level with the gain low (for the `level` file)
static std::atomic<bool> knob_says{false};
static double knob_room() { // what the screen's white is to be: the knob's, if it has the say, else the budget
  static int given_seen = -1, rest = -1, last = -1;
  static uint32_t last_ms;
  const menu::Pot &p = menu::pots[0];
  const uint32_t ms = millis();
  int reading = p.job == menu::JOB_OWN ? p.reading : -1;
  if (reading >= 0) last = reading, last_ms = ms;
  else if (p.job == menu::JOB_OWN && last >= 0 && ms - last_ms < KNOB_GONE_MS) reading = last;
  else last = -1;
  if (const int given = setting_given; given != given_seen) given_seen = given, knob_says = false, rest = reading;
  if (reading < 0) return knob_says = false, rest = -1, budget.load(); // no pot: the setting. One found later rests where it is found
  if (ms < KNOB_SETTLES_MS) return knob_says = false, rest = reading, budget.load(); // (the start: above)
  if (static bool begun; !begun) begun = true, knob_says = true; // (at a start the knob has it, whatever was given until now)
  if (!knob_says && rest < 0) rest = reading;
  if (!knob_says && reading != rest) knob_says = true;
  if (!knob_says) return budget.load();
  const int slack = menu::potk.slack, at = reading >= menu::POT_TOP - slack ? menu::POT_TOP : reading <= slack ? 0 : reading; // (a stop is the end itself: the held reading may stand a slack short of it)
  return KNOB_LEAST * pow((double)KNOB_MOST / KNOB_LEAST, at / (double)menu::POT_TOP);
}
static bool dim_changed() {
  const double boost = std::max(1.0, (double)fit_glow_boost()), curve = contrast / 100.0;
  // What the screen's white is to be, and what the frame's full white is: both as the menu's level with the gain low.
  // The start-up picture: at the menu's own level, scaled down to its ceiling (its last frames fill the panel).
  // The desktop: white is the budget, as far as the chips' sixteen bits go at the gain that is set; the frame's
  // level is that times the boost, no further than the same.
  const bool start = booting_now();
  const double most = 65535.0 * gain_now();
  const double room = start ? std::min((double)std::min(budget.load(), BOOT_ROOM), brightness_now()) : std::min(knob_room(), most);
  room_is = (int)(room + 0.5);
  const double top = start ? brightness_now() : std::min(most, room * boost);
  const int made = start ? 0 : std::max(1, (int)(top / gain_now() + 0.5));
  const double share = std::min(1.0, room / top), scale = pow(share, 10.0 / px::knobs.gamma);
  const double more = pow(std::min(1.0, share * boost), 10.0 / px::knobs.gamma);
  if (made != white) white = made, dimmed = -1; // (another level: every pixel again)
  if (scale == dimmed && curve == curved && boost == boosted) return false;
  for (int v = 0; v < 256; v++) dim[v] = (uint8_t)(255 * pow(v / 255.0, curve) * scale + 0.5); // (white is the budget whatever the curve)
  for (int v = 0; v < 256; v++) over[v] = (uint8_t)(255 * pow(v / 255.0, curve) * more + 0.5);
  return dimmed = scale, curved = curve, boosted = boost, true;
}

static void unmap() {
  if (mapped) munmap(mapped, mapped_bytes);
  mapped = nullptr, pixels = nullptr;
}
// Xvfb's file is an XWD picture: a header of big-endian 32-bit fields, the colour map, the pixels.
static bool map() {
  const int fd = open((run() + "/x/Xvfb_screen0").c_str(), O_RDONLY);
  struct stat st;
  if (fd < 0 || fstat(fd, &st) || st.st_size < 100) return fd >= 0 && close(fd), false;
  void *const m = mmap(nullptr, st.st_size, PROT_READ, MAP_SHARED, fd, 0);
  close(fd);
  if (m == MAP_FAILED) return false;
  auto field = [&](int n) {
    const uint8_t *p = (const uint8_t *)m + 4 * n;
    return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
  };
  const size_t at = (size_t)field(0) + (size_t)field(19) * 12; // the header, then 12 bytes for each colour of the map
  const bool fits = field(4) == SW && field(5) == SH && field(11) == 32 && field(12) == SW * 4 && field(7) == 0 && // (7: least significant byte first)
                    field(14) == 0xFF0000 && field(15) == 0xFF00 && field(16) == 0xFF && at + SW * SH * 4 <= (size_t)st.st_size;
  if (!fits) {
    snprintf(trouble, sizeof trouble, "the X screen is %ux%u at %u bits, not %dx%d at 32 (Xvfb -screen 0 %dx%dx24)", field(4), field(5), field(11), SW, SH, SW, SH);
    return munmap(m, st.st_size), false;
  }
  recursive_mutex_enter_blocking(&frame_lock);
  unmap();
  mapped = m, mapped_bytes = st.st_size, mapped_file = st.st_ino, pixels = (const uint8_t *)m + at;
  recursive_mutex_exit(&frame_lock);
  return *trouble = 0, true;
}

// ---- the board's start: the start's own log in small white letters, and over it the Jumperless mark, as wide as the
// start has got (the top of this file) ----
// Kevin, 2026-12-13: "the boot sequence should just be the logo zoom animation (it acts as a progress bar that actually
// tracks the progress), on top of the terminal output in rainbowy small font". So: the system's log scrolls by as it is
// written (journalctl, followed; a line's words without its time and the board's name), and the mark is as wide as the
// share of lines this start has written, of those the start before had written when its desktop came (the file
// desk/boot.lines, kept by this). It grows with the work done, not with the clock: a start that hangs stands still. With
// the desktop there the view goes on through the mark, the zoom's remaining frames at ZOOM_MS each, and the desktop shows.
constexpr size_t PICTURE = (size_t)SW * SH * 3;
constexpr double ZOOM_MS = 22, GROW_MS = 45; // a frame of the flight through the mark; and the mark grows a frame in this long at the most (the lines come in bursts)
constexpr double GIVE_UP_S = 60;             // no desktop by then: Hubba's patterns after all
constexpr int BOOT_COLS = SW / 4, BOOT_ROWS = SH / 6; // the log's letters are 4 by 6 (boot_font.h): 33 to a line, 26 lines
constexpr int BOOT_LEVEL = 4096;             // no brighter than this at low gain, whatever the desktop is set to: the flight through the mark fills the panel
static const uint8_t *boot_pictures;         // boot.bin's zoom frames. Guarded by frame_lock
static const uint8_t *boot_wide;             // ...and how wide the mark is in each: eighths of a pixel, two bytes, the low one first
static void *boot_map;
static size_t boot_bytes;
static int boot_frames;
static std::atomic<int> booting{0}; // 0 no, 1 from the next look of the main loop, 2 showing
static bool booting_now() { return booting == 2; }
static_assert(BOOT_LEVEL == BOOT_ROOM, "the start-up picture's ceiling is said twice, and differently");
static uint64_t boot_began, boot_stepped; // when the pictures began; when the mark last grew a frame
static int boot_frame = -1;               // the frame that shows
static char boot_text[BOOT_ROWS][BOOT_COLS + 1]; // the log's last lines, round and round. Guarded by frame_lock, as the two below
static unsigned boot_row;                 // how many lines have gone into it
static int boot_lines, boot_lines_expected = 330; // lines written since the pictures began; the start before's count when its desktop came
static unsigned boot_text_shown = ~0u;
static int boot_log = -1; // the log's pipe, and who writes it
static pid_t boot_log_pid;

// The frame for a share of the start done: the last whose mark is no wider than that share of the screen. (At 1 that
// is the mark as wide as the screen: the frames after it are the flight through.)
static int boot_frame_for(double share, const uint8_t *wide, int frames) {
  int frame = 0;
  for (int n = 0; n < frames; n++)
    if ((wide[2 * n] | wide[2 * n + 1] << 8) / 8.0 <= share * SW) frame = n;
  return frame;
}
// A line of the log, "[   12.345678] Hubba systemd[1]: Started ...": its words from "systemd[1]:" on into the ring, and
// counted if it was written after the pictures began (the first ones are older: they fill the screen, and say nothing
// of how far this start has got). -> whether it was counted.
static bool boot_line(const char *line) {
  double at = -1;
  const char *words = line;
  if (*line == '[') {
    at = atof(line + 1);
    if (const char *close = strchr(line, ']')) {
      for (words = close + 1; *words == ' ';) words++;
      if (const char *space = strchr(words, ' ')) words = space + 1; // (past the board's name)
    }
  }
  recursive_mutex_enter_blocking(&frame_lock);
  snprintf(boot_text[boot_row++ % BOOT_ROWS], BOOT_COLS + 1, "%s", words);
  const bool counted = at * 1e6 >= boot_began;
  boot_lines += counted;
  recursive_mutex_exit(&frame_lock);
  return counted;
}
// The log, followed: HUBBA_BOOT_LOG's command if there is one (a trial), on the board journalctl. Its lines come down a pipe.
static void boot_log_begin() {
  const char *command = getenv("HUBBA_BOOT_LOG");
  if (!command && hw::real) command = "exec journalctl -b -f -n 30 -o short-monotonic --no-pager 2>/dev/null";
  int ends[2];
  if (!command || pipe(ends)) return;
  posix_spawn_file_actions_t does;
  posix_spawnattr_t how;
  posix_spawn_file_actions_init(&does), posix_spawn_file_actions_adddup2(&does, ends[1], 1), posix_spawn_file_actions_addclose(&does, ends[0]);
  posix_spawnattr_init(&how), posix_spawnattr_setflags(&how, POSIX_SPAWN_SETPGROUP), posix_spawnattr_setpgroup(&how, 0); // (a group of its own: the shell and what it runs are stopped together)
  char *const words[] = {(char *)"sh", (char *)"-c", (char *)command, nullptr};
  const bool began = !posix_spawn(&boot_log_pid, "/bin/sh", &does, &how, words, environ);
  posix_spawn_file_actions_destroy(&does), posix_spawnattr_destroy(&how), close(ends[1]);
  if (!began) return void((close(ends[0]), boot_log_pid = 0));
  fcntl(ends[0], F_SETFL, O_NONBLOCK), fcntl(ends[0], F_SETFD, FD_CLOEXEC), boot_log = ends[0];
}
static void boot_log_end() {
  if (boot_log >= 0) close(boot_log), boot_log = -1;
  if (boot_log_pid > 0) kill(-boot_log_pid, SIGTERM); // (waited for in boot_read: nothing is left a zombie)
}
// The main loop: the log's new lines; and its writer, once stopped, waited for.
static void boot_read() {
  static char part[400];
  static size_t have;
  if (boot_log < 0) {
    if (boot_log_pid > 0 && waitpid(boot_log_pid, nullptr, WNOHANG)) boot_log_pid = 0;
    return;
  }
  for (ssize_t n; (n = read(boot_log, part + have, sizeof part - have)) > 0;) {
    have += n;
    for (char *end; (end = (char *)memchr(part, '\n', have));) {
      *end = 0, boot_line(part);
      have -= end + 1 - part, memmove(part, end + 1, have);
    }
    if (have == sizeof part) have = 0; // (a line longer than that: let go)
  }
}

// main.cpp's setup() asks this once the settings are read, before the first picture
// (HUBBA_START_HOOK): the desktop or the start-up pictures, and no pattern before them.
static void start() {
  const char *named = getenv("HUBBA_BOOT");
  const bool desktop = !access((run() + "/desk").c_str(), F_OK); // Hubba started again under a running desktop
  if (!desktop && (named || hw::now_us() < 60000000)) {
    const int fd = open(named ? named : "desk/boot.bin", O_RDONLY);
    struct stat st;
    uint8_t head[14];
    if (fd >= 0 && !fstat(fd, &st) && read(fd, head, sizeof head) == sizeof head && !memcmp(head, "JLBOOT2\n", 8) && (head[8] | head[9] << 8) == SW &&
        (head[10] | head[11] << 8) == SH && (head[12] | head[13] << 8) > 0 && (size_t)st.st_size == sizeof head + (head[12] | head[13] << 8) * (2 + PICTURE))
      if (void *m = mmap(nullptr, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0); m != MAP_FAILED)
        boot_map = m, boot_bytes = st.st_size, boot_frames = head[12] | head[13] << 8, boot_wide = (const uint8_t *)m + sizeof head, boot_pictures = boot_wide + 2 * boot_frames;
    if (fd >= 0) close(fd);
    if (FILE *f = fopen("desk/boot.lines", "r")) { // how many lines the start before had written when its desktop came
      if (int lines; fscanf(f, "%d", &lines) == 1 && lines >= 20 && lines < 100000) boot_lines_expected = lines;
      fclose(f);
    }
  }
  if (!desktop && !boot_pictures) return;
  pattern_before_video = pattern, pattern = px::USB_VIDEO; // (black until the first of them is drawn)
  if (boot_pictures) booting = 1;
}
static int top_kept = -1; // the picture's top as the data folder's file `top` has it: 0 left, 1 right (-1: nothing read or written yet; top_read, below)
static void boot_end() { // (under frame_lock)
  if (booting == 2) {
    if (hw::real) // (to the log: nobody may have been looking)
      fprintf(stderr, "The start-up picture showed from %.1f s to %.1f s into the board's start, %d lines of the log in that time (%d the start before): %s.\n", boot_began / 1e6, hw::now_us() / 1e6,
              boot_lines, boot_lines_expected, on ? "the desktop came" : "no desktop came");
    if (on && boot_lines >= 20 && !getenv("HUBBA_BOOT")) board::spit("desk/boot.lines", std::to_string(boot_lines) + "\n"); // the next start's measure
  }
  boot_log_end();
  booting = 0, dimmed = -1;
#ifdef HUBBA_UPRIGHT
  if (top_kept >= 0) px::turn = top_kept; // (the desktop's word may be another by now than the one the start read: top_read, below)
#endif
  if (boot_map) munmap(boot_map, boot_bytes);
  boot_map = nullptr, boot_pictures = nullptr;
}
static const int BOOT_INK = 153; // how bright the log's letters are, of 255: six tenths of the mark, which is to stand out over them. A screen full of them is a ninth of a white screen's light at the start's level
static void boot_show(uint64_t now) {
  const uint8_t ink = dim[BOOT_INK]; // the letters: white (in the rainbow's colours until 2026-12-13; Kevin: "the boot text should actually be white")
  const int full = boot_frame_for(1.0, boot_wide, boot_frames);
  const int to = on ? boot_frames - 1 : std::min(full, boot_frame_for(std::min(0.97, (double)boot_lines / std::max(1, boot_lines_expected)), boot_wide, boot_frames));
  if (on && boot_frame >= boot_frames - 1 && now - boot_stepped >= ZOOM_MS * 1000) return boot_end();
  int frame = boot_frame;
  if (frame < 0) frame = 0, boot_stepped = now;
  else if (frame < to && now - boot_stepped >= (on ? ZOOM_MS : GROW_MS) * 1000) frame++, boot_stepped = now;
  if (!dim_changed() && frame == boot_frame && boot_row == boot_text_shown) return;
  boot_frame = frame, boot_text_shown = boot_row;
  memset(fb, 0, sizeof fb);
  for (int r = 0; r < BOOT_ROWS; r++) { // the log: the newest line at the bottom
    const char *line = boot_text[(boot_row + r) % BOOT_ROWS];
    for (int c = 0; c < BOOT_COLS && line[c]; c++) {
      const uint8_t *rows = BOOT_FONT[line[c] >= ' ' && line[c] <= '~' ? line[c] - ' ' : 0];
      for (int y = 0; y < 6; y++)
        for (int x = 0; x < 4; x++)
          if (rows[y] & (8 >> x)) {
            uint8_t *lit = fb + ((size_t)(6 * r + y) * SW + 4 * c + x) * 3;
            lit[0] = lit[1] = lit[2] = ink;
          }
    }
  }
  const uint8_t *mark = boot_pictures + (size_t)frame * PICTURE; // the mark over it, wherever it is not black
  for (size_t at = 0; at < PICTURE; at += 3)
    if (mark[at] + mark[at + 1] + mark[at + 2] > 40) fb[at] = dim[mark[at]], fb[at + 1] = dim[mark[at + 1]], fb[at + 2] = dim[mark[at + 2]];
  stream_is_video = false;
  show_frame();
}

// The frame thread, after each loop1(): the screen onto the panel when it has changed.
static_assert(SW == FIT_W && SH == FIT_H, "the fit places the probe on another picture than the X screen (fit.h)");
static void show() {
  static uint8_t last[SW * SH * 4]; // the screen as the panel shows it
  static uint8_t glow[SW * SH * 4];  // the probe's light over it (fit.h: fit_glow), in the arrow's place
  static unsigned glow_seen;
  static bool turned;
  static uint64_t look_at;
  if (!on && booting != 2) return void(dimmed = -1); // (so the first look after it comes on draws)
  const uint64_t now = hw::now_us();
  if (now < look_at) return;
  // A look is a comparison of 86 KB (a twentieth of a millisecond): every 4 ms. Pictures are held to `fps` a
  // second (each is 12 ms of sending) by turns that come `fps` times a second and are kept, two at the most:
  // the probe's light, which changes every round while it is lit, takes a turn only when two are there, so one
  // is always left for the SCREEN, and a change of that (the answer to a tap) goes within 4 ms, not at the
  // light's next turn (57 ms late with `fps` at 20, measured). A screen that keeps changing gets `fps` too.
  static uint64_t looked_at;
  static double turns = 2;
  turns = std::min(2.0, turns + (now - looked_at) * 1e-6 * fps), looked_at = now;
  look_at = now + 4000;
  recursive_mutex_enter_blocking(&frame_lock);
  if (booting == 2 && pattern == px::USB_VIDEO) boot_show(now);
  else if (on && pixels && pattern == px::USB_VIDEO) {
    const bool right = turned_right();
    const bool glowed = fit_glow_changed(glow_seen) && turns >= 2;
    if (const bool other = dim_changed(); other || glowed || right != turned || (turns >= 1 && memcmp(last, pixels, sizeof last))) {
      fit_glow(glow, &glow_seen), turns = std::max(0.0, turns - 1);
      memcpy(last, pixels, sizeof last); // (a copy: the X server draws while this reads. What it catches half done, the next look puts right)
      turned = right;
      for (int sy = 0; sy < SH; sy++)
        for (int sx = 0; sx < SW; sx++) {
          const uint8_t *from = last + (sy * SW + sx) * 4, *lit = glow + (sy * SW + sx) * 4;
          uint8_t *to = fb + (sy * SW + sx) * 3;
          if (!lit[3]) to[0] = dim[from[2]], to[1] = dim[from[1]], to[2] = dim[from[0]];
          else if (boosted <= 1) // the light lies over the picture, as much of it as it is bright, before the dimming: the brightness budget holds for it too
            for (int c = 0; c < 3; c++) to[c] = dim[from[2 - c] + (lit[c] - from[2 - c]) * lit[3] / 255];
          else // ...or, boosted, after it: the picture at its brightness, the light at its own
            for (int c = 0; c < 3; c++) to[c] = (uint8_t)(dim[from[2 - c]] + (over[lit[c]] - dim[from[2 - c]]) * lit[3] / 255);
        }
      stream_is_video = false; // (fb is not what the stream was made from: encode all of it)
      show_frame(), pictures++;
      // When that picture was on the panel, by the clock every program on the board can read (CLOCK_MONOTONIC, ns),
      // in the file `shown`: desk/latency.py times the desktop's answers by it.
      static const int stamp = open((run() + "/shown").c_str(), O_WRONLY | O_CREAT, 0644);
      timespec t;
      clock_gettime(CLOCK_MONOTONIC, &t);
      char text[24];
      if (stamp >= 0 && pwrite(stamp, text, snprintf(text, sizeof text, "%020llu\n", (unsigned long long)t.tv_sec * 1000000000ull + t.tv_nsec), 0) < 0) {}
    }
  }
  recursive_mutex_exit(&frame_lock);
}

static void enter() {
  recursive_mutex_enter_blocking(&frame_lock);
  if (pattern != px::USB_VIDEO) pattern_before_video = pattern;
  pattern = px::USB_VIDEO; // what main.cpp already knows how to leave alone: no animation, no on-screen menu, never saved as the start-up pattern
  on = true;
  recursive_mutex_exit(&frame_lock);
}
static void leave() {
  on = false;
  if (booting) recursive_mutex_enter_blocking(&frame_lock), boot_end(), recursive_mutex_exit(&frame_lock);
  if (pattern == px::USB_VIDEO) {
    // The desktop's last picture out of the frame first: a pattern that does not draw the panel's last rows left
    // the list's feet and the top of the keyboard's tab there until its menu was opened (Kevin's film, 2026-12-30).
    recursive_mutex_enter_blocking(&frame_lock), memset(fb, 0, sizeof fb), recursive_mutex_exit(&frame_lock);
    apply(menu::set(menu::item("pattern"), pattern_before_video, true));
  }
}

// The magnet's place to the input program, fifty times a second while the sensors answer.
static void to_input(const char *text, size_t n) {
  static const int sock = [] {
    const int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    fcntl(fd, F_SETFL, O_NONBLOCK), fcntl(fd, F_SETFD, FD_CLOEXEC);
    return fd;
  }();
  static sockaddr_un to = [] {
    sockaddr_un a{};
    a.sun_family = AF_UNIX;
    snprintf(a.sun_path, sizeof a.sun_path, "%s/input", run().c_str());
    return a;
  }();
  sendto(sock, text, n, 0, (sockaddr *)&to, sizeof to); // (nobody there: it is dropped)
}
static void probe(uint64_t now) {
  static uint64_t at;
  if (now < at) return;
  const FitNow f = fit_now();
  if (!f.frames) return void(at = now + 100000); // no sensor answers
  const int ok = f.tracking;
  static int was_ok;
  // The probe gone into its holder, or come out of it (fit.cpp: the holder's move): said to the desktop once, as it
  // happens, so that what the way there did to the pointer can be undone (deskd.py: "dock").
  static int was_docked = -1;
  if (f.docked >= 0 && f.docked != was_docked) {
    if (was_docked >= 0) to_input(f.docked ? "dock 1" : "dock 0", 6);
    was_docked = f.docked;
  }
  // Sixty times a second while there is a fit, whatever `fps` is (that is the light's: at twenty pictures a second
  // the pointer was up to 50 ms behind, when it went by `fps`); ten times a second while there is none, and the
  // file not at all (it is stale after 0.3 s, which says the same): a hundred lines and a hundred files a second
  // with nobody at the panel were a fifth of a core here and a tenth in deskd.py.
  at = now + (ok || was_ok ? 16667 : 100000);
  char line[160];
  to_input(line, snprintf(line, sizeof line, "f %.2f %.2f %.2f %d %.1f %.2f %.2f %.2f", f.x, f.y, f.z, ok, f.error_mm, f.px, f.py, f.height_mm));
  const bool write = ok || was_ok; // (the last one says OK 0)
  was_ok = ok;
  // ...and for any other program (the Testolomew app follows it): the same and the probe's lean, in the file `magnet`
  static const std::string file = run() + "/magnet";
  if (!write) return;
  if (FILE *m = fopen((file + ".new").c_str(), "w")) {
    fprintf(m, "%.2f %.2f %.2f %d %.1f %.2f %.2f %.2f %.3f %.3f %.3f %.0f %.3f %.3f %.2f\n", f.x, f.y, f.z, ok, f.error_mm, f.px, f.py, f.height_mm, f.mx, f.my, f.mz, f.strength, f.lx, f.ly,
            f.raw_mm); // (the fifteenth: the height over the rests' surface without the grid, for the calibration's slide)
    fclose(m), rename((file + ".new").c_str(), file.c_str());
  }
}

// The power key (Kevin, 2026-12-26: "it doesn't seem like the power button actually wakes the device, just turns it
// off"; "when I hit the power button to turn it off, it still doesn't turn back on"). The case's button is the board's
// power key, and at a press of it logind powers the board off; with the cell on the board's own pin nothing starts
// it again but that button held 0.6 s. So while the desktop lives the key is the desktop's (deskd.py: power_button:
// asleep it wakes, awake it sleeps), and logind is kept from acting on it: a child of this program holds logind's
// "handle-power-key" lock (only root may) WHILE any of these holds: the panel is out; the desktop has said "key
// ours" within KEY_OURS_S (it says so once a minute: a desktop that has died gives the key back to logind); a
// "panel on" came within two seconds (the press that woke it, and one more in impatience). Held eight seconds the
// button cuts the supply in the power chip itself, whatever any program does.
static pid_t key_holder = -1;
static uint64_t key_ours_until, key_grace_until;
constexpr int KEY_OURS_S = 150;
static void key_tick() { // (from poll(), fifty times a second)
  const uint64_t now = hw::now_us();
  const bool want = hw::panel_out || now < key_ours_until || now < key_grace_until;
  static uint64_t tried; // (a holder that dies at once, a command the shell will not take: once a second, not fifty times)
  if (want && key_holder <= 0 && now - tried >= 1000000) {
    tried = now;
    const char *does = getenv("HUBBA_KEYHOLD"); // (the check's stand-in. The words are fixed here: nothing of the file reaches the shell)
    if ((key_holder = fork()) == 0) {
      setpgid(0, 0); // (a group of its own: the lock's holder and the sleep it runs go together)
      execl("/bin/sh", "sh", "-c", does ? does : "exec systemd-inhibit --what=handle-power-key --who=hubba --why=case-button-sleeps-and-wakes-the-panel --mode=block sleep infinity", (char *)nullptr);
      _exit(127);
    }
  } else if (!want && key_holder > 0) {
    kill(-key_holder, SIGTERM), kill(key_holder, SIGTERM);
  }
  if (key_holder > 0 && waitpid(key_holder, nullptr, WNOHANG) == key_holder) key_holder = -1; // (gone: by the line above, or by itself: begun again at the next look if still wanted)
}

// A line from a program on the board (the `say` file).
static void said(char *line) {
  if (!strcmp(line, "boot over")) { // the desktop's start-up app is Hubba's own patterns: no desktop is coming
    if (booting && !on) leave();
  } else if (!strcmp(line, "next")) {
    if (!on) apply(menu::set(menu::item("pattern"), px::next_show(pattern, LittleFS.exists(IMAGE_FILE))));
  } else if (!strncmp(line, "osd ", 4) && line[4] && !line[5]) {
    control_key(line[4]); // (main.cpp's loop does the rest, as for the same key from the terminal)
  } else if (!strncmp(line, "level ", 6)) { // Settings' Brightness, changed there: the setting has the say until the knob is next turned (even if it is the level the file already has)
    if (const int lvl = atoi(line + 6); lvl >= 16 && lvl <= KNOB_MOST) budget = lvl, setting_given++;
  } else if (!strcmp(line, "click list")) { // the clicker's patterns, into the file `click`
    const std::string to = run() + "/click";
    if (FILE *f = fopen((to + ".new").c_str(), "w")) click::list(f), fclose(f), rename((to + ".new").c_str(), to.c_str());
  } else if (!strncmp(line, "click", 5) && (!line[5] || line[5] == ' ')) {
    click::say(line + 5); // "click tap", "click tap=10 40 10", "click 15 30 15" (click.h)
  } else if (!strncmp(line, "fit ", 4)) {
    fit_say(line + 4); // "fit zero", "fit learn": the magnet fit's (fit.h)
  } else if (!strcmp(line, "glow list") || !strcmp(line, "track list")) { // the probe's light's levers, or the tracking's, into the file `glow` or `track` (the Settings app's Light and Tracking pages)
    const bool glow = *line == 'g';
    const std::string to = run() + (glow ? "/glow" : "/track");
    if (FILE *f = fopen((to + ".new").c_str(), "w")) (glow ? fit_glow_list : fit_track_list)(f), fclose(f), rename((to + ".new").c_str(), to.c_str());
  } else if (!strcmp(line, "list")) { // every setting as tools/knob.py's `list` has it, into the `knobs` file (the Settings app's Panel page)
    const std::string to = run() + "/knobs";
    if (FILE *f = fopen((to + ".new").c_str(), "w")) {
      menu::list_lines([f](const char *text) { fprintf(f, "%s\n", text); });
      fclose(f), rename((to + ".new").c_str(), to.c_str());
    }
  } else if (!strcmp(line, "panel off")) { // deskd.py's "Sleep after": nobody at it, the panel's supply off (board/link.h: panel_sleep)
    hw::panel_sleep(true);
  } else if (!strcmp(line, "panel on") || !strcmp(line, "re-init panel")) { // ...and back, its chips set up again. "re-init panel" brings it back too: A and B held five seconds is toy.h's, and works with the desktop hung
    if (hw::panel_out) key_grace_until = hw::now_us() + 2000000;
    hw::panel_sleep(false);
    apply(FX_CONFIG); // the menu's own action: the config and the frame written again
  } else if (!strcmp(line, "key ours")) { // deskd.py, once a minute: the power key is the desktop's (key_tick)
    const char *s = getenv("HUBBA_KEY_OURS_S"); // (the check's: a shorter time)
    key_ours_until = hw::now_us() + (uint64_t)(s ? atoi(s) : KEY_OURS_S) * 1000000;
  } else if (!strcmp(line, "reboot")) { // the Settings app's Reboot (Kevin, 2026-12-13): the desktop's user may not, and this program is root
    const char *does = getenv("HUBBA_REBOOT"); // (the check's stand-in. The words are fixed here: nothing of the file reaches the shell)
    if (system(does ? does : "systemctl --no-block reboot")) {}
  } else if (!strcmp(line, "power off")) { // Settings' Power off, and deskd.py's "Off after" (Kevin, 2026-12-20): as "reboot". On the power bank the 5 V goes half a minute after the board's draw has, and the key brings both back
    const char *does = getenv("HUBBA_POWEROFF"); // (the check's stand-in)
    if (system(does ? does : "systemctl --no-block poweroff")) {}
  } else if (char *eq = strchr(line, '=')) {
    *eq = 0;
    const menu::Item *const it = menu::find(line);
    if (it && it->kind != K_ACTION && !it->confirm && (eq[1] == '+' || eq[1] == '-') && !eq[2]) { // "name=+", "name=-": one arrow press, as at the menu
      if (const int fx = menu::set(*it, menu::step(*it, menu::get(*it), eq[1] == '+' ? 1 : -1))) apply(fx);
    } else if (const int fx = menu::set_by_text(line, eq + 1); fx > 0) apply(fx);
  }
}

// ...under the frames' lock: what a line changes (the panel's set-up, the data rate, the pattern) the frames' thread
// is as a rule in the middle of using, and a set-up written into the middle of a frame may not take (2026-12-13: the
// Settings app's "Re-init panel" and its Panel page's steps ran without it).
static void say(char *line) {
  recursive_mutex_enter_blocking(&frame_lock);
  said(line);
  recursive_mutex_exit(&frame_lock);
}

// The main loop, fifty times a second: the `desk` file come or gone, a new X server, the `say` file.
#ifdef HUBBA_UPRIGHT
// The picture's top, kept for the next start (Kevin, 2026-12-20: Settings' Rotation, which the start-up pictures did
// not follow: they come before any desktop and went by `--top` on the unit's line, root's to change). The data
// folder's file `top` has the word the `desk` file last had: written when that word is another, read by hubba.cpp
// before the first picture unless `--top` was given. With Auto rotate it is the way the thing was last held.
// The START-UP pictures follow that word, all of them, to their end: the desktop's own word, if it is another
// by then, turns the picture when the start-up is over (boot_end), not in the middle of the flight through the mark.
// (From 2026-12-20 to 2026-12-26 they stood the OTHER way up from it: Kevin on the 20th, having seen two starts
// that followed it, "rotate startup 180 from now"; on the 26th, the panel in its case and Rotation set for it,
// "flip the startup thing 180 degrees, it should match the rotation".)
static void top_read() {
  char word[8] = "";
  if (FILE *f = fopen(board::path("top").c_str(), "r")) {
    if (fscanf(f, "%7s", word) == 1 && (!strcmp(word, "left") || !strcmp(word, "right"))) top_kept = !strcmp(word, "right"), px::turn = top_kept;
    fclose(f);
  }
}
static void top_keep(int right) { // (from poll(), fifty times a second: a write only when the word is another)
  if (right == top_kept) return;
  top_kept = right; // (written or not: a folder that cannot be written is not tried fifty times a second)
  const std::string file = board::path("top");
  if (FILE *f = fopen((file + ".new").c_str(), "w")) fputs(top_kept ? "right\n" : "left\n", f), fclose(f), rename((file + ".new").c_str(), file.c_str());
}
#endif

static void poll(uint64_t now) {
  static uint64_t at;
  static const std::string dir = run(), flag = dir + "/desk", said = dir + "/say";
  static bool made;
  if (now < at) return;
  at = now + 20000; // (fifty looks a second: a tap in the Settings app is answered in a fiftieth of one. Each look is a few names asked of a file system in memory)
  if (!made) made = true, mkdir(dir.c_str(), 01777), chmod(dir.c_str(), 01777); // (anyone's: the desktop does not run as root)
  key_tick();
  if (static uint32_t holds; holds != click::hold_changes) holds = click::hold_changes, fit_say("moved"); // a relay held in or let go (click.h): a field that stands at the sensors, unlike from one to the next. The fit takes a new zero of each (fit.cpp: "moved")
  { // The screen's white as it is, for Settings' Brightness row, which the knob may have set: the file `level`, "<level> knob" or "<level> setting", written when it changes.
    static int told = -1;
    static bool told_knob;
    if (const int is = room_is; on && is && (is != told || told_knob != knob_says)) {
      told = is, told_knob = knob_says;
      if (FILE *f = fopen((dir + "/level.new").c_str(), "w")) fprintf(f, "%d %s\n", is, told_knob ? "knob" : "setting"), fclose(f), rename((dir + "/level.new").c_str(), (dir + "/level").c_str());
    }
  }
  if (booting == 1) boot_began = now, boot_log_begin(), booting = 2; // (not before setup() is through: the frame thread shows them)
  boot_read();
  if (booting == 2 && (pattern != px::USB_VIDEO || (!on && now - boot_began > GIVE_UP_S * 1e6))) leave(); // a pattern was chosen, or no desktop came
  bool want = false;
  if (const int fd = open(flag.c_str(), O_RDONLY); fd >= 0) {
    char text[40] = "", turn[8] = "";
    int lvl = 0, con = 0, rate = 0;
    want = true;
    if (read(fd, text, sizeof text - 1) > 0 && sscanf(text, "%d %7s %d %d", &lvl, turn, &con, &rate) >= 1) {
      // (to KNOB_MOST: until 2026-12-26 this stopped at 65535, and Settings' steps over 200 %, 65536 to 196608, were
      // not taken at all. The FILE's level is what is watched for a change, not the budget: "level N" in `say` sets the
      // budget before the desktop has written the file, which still has the level of before.)
      static int file_level = -1;
      if (lvl >= 16 && lvl <= KNOB_MOST && lvl != file_level) setting_given += file_level >= 0, file_level = lvl, budget = lvl; // (the first look at the file in this run is the desktop as it starts, or as it stood: the level without the knob, but no say taken from the knob)
      contrast = con >= 25 && con <= 400 ? con : 100; // (a file without one: as the picture is)
      fps = rate >= 5 && rate <= 120 ? rate : 60;
#ifdef HUBBA_UPRIGHT
      if (*turn) { // the desktop's word: kept for the next start, and the picture's top once the start-up pictures are through
        top_keep(!strcmp(turn, "right"));
        if (booting != 2) px::turn = top_kept;
      }
#endif
    }
    close(fd);
  }
  if (on && pattern != px::USB_VIDEO) on = want = false, unlink(flag.c_str()); // a pattern was chosen some other way: the desktop is off until asked for again
  struct stat st;
  if (want && (!mapped || stat((dir + "/x/Xvfb_screen0").c_str(), &st) || st.st_ino != mapped_file)) map(); // (a new X server makes a new file)
  if (want && !on && mapped) enter();
  else if (!want && on) leave();
  if (FILE *f = fopen(said.c_str(), "r")) {
    unlink(said.c_str());
    for (char line[80]; fgets(line, sizeof line, f);) line[strcspn(line, "\r\n")] = 0, (strncmp(line, "click", 5) ? say : desk::said)(line); // (a click touches no frame: it does not wait for their lock)
    fclose(f);
  }
  // The fit's levers, the `fit` file (deskd.py writes it whole from the desktop's settings): read when it is another file than last time.
  static ino_t levers_file;
  static time_t levers_time;
  if (!stat((dir + "/fit").c_str(), &st) && (st.st_ino != levers_file || st.st_mtime != levers_time)) {
    levers_file = st.st_ino, levers_time = st.st_mtime;
    if (FILE *f = fopen((dir + "/fit").c_str(), "r")) {
      for (char line[200]; fgets(line, sizeof line, f);) line[strcspn(line, "\r\n")] = 0, fit_say(line); // (the map is six numbers: a long line)
      fclose(f);
    }
  }
}

static void status(FILE *f) {
#ifdef HUBBA_UPRIGHT
  fprintf(f, "upright  the picture is %d x %d, its top at the panel's %s edge\n", px::W, px::H, px::turn ? "right" : "left");
#endif
  if (booting) fprintf(f, "boot   the start-up picture: the mark's frame %d of %d, %d of the %d lines the last start's log had, no brighter than level %d at low gain\n", boot_frame + 1, boot_frames, boot_lines, boot_lines_expected, std::min(budget.load(), BOOT_LEVEL));
  else if (on) {
    const double room = room_is.load() ? (double)room_is.load() : std::min((double)budget.load(), 65535.0 * gain_now()); // (as it IS: until 2026-12-26 this said the budget, whatever the knob made of it)
    fprintf(f, "desk   the X screen, its white as bright as level %.0f at low gain (%.0f %% of what the menu's own level and gain make; %s, the setting is %d), the frames at level %d: the probe's light up to %.1f times the screen's white; %d pictures in the last second, %d a second at the most\n",
            room, 100 * room / brightness_now(), knob_says ? "the knob has the say" : "the setting has the say", budget.load(), white.load(), white.load() * gain_now() / room, pictures.exchange(0), fps.load());
  }
  else if (*trouble) fprintf(f, "desk   %s\n", trouble);
}
} // namespace desk

static void desk_start() { desk::start(); }
// The level a frame is made with (main.cpp asks at every frame): the menu's own, or with the desktop showing the
// desktop's (desk.h's "Brightness", at its top). Not the start-up picture: that is at the menu's level, scaled down.
static int desk_level(int menu) {
  const int made = desk::white;
  return desk::on && pattern == px::USB_VIDEO && !desk::booting_now() && made > 0 ? made : menu;
}
// main.cpp's host_command asks this first: true if the line was for the board, not the panel.
static bool desk_host(const char *line) {
  static const std::string flag = desk::run() + "/desk";
  if (!strncmp(line, "hid ", 4)) return desk::to_input(line + 4, strlen(line + 4)), true;
  if (!strcmp(line, "desk on")) {
    const int fd = open(flag.c_str(), O_WRONLY | O_CREAT, 0666); // (left as it is if it is there: its text is the desktop's settings)
    return fd >= 0 && !close(fd);
  }
  if (!strcmp(line, "desk off")) return unlink(flag.c_str()), true;
  return false;
}
