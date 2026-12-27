# testolomew

The Testolomew firmware's screen, running live as a native X11 program at 135 x 160: one app of the
Hubba desktop on the LED matrix. It is the whole firmware (its `setup()`, its scheduler, every app, the
locator) built for Linux the way Testolomew's `tools/hostsim` builds it for a PC, with a window in place
of the LCD, the keyboard and mouse in place of the panel's controls, and a simulated probe in place of the
sensors: it moves by itself, or (`--probe`, as the desktop starts it) it goes where Hubba's fit has the real
one over the panel.

## Build

On the board, with a copy of the Testolomew tree at `~/Testolomew` (its `src/`, `tools/hostsim/`, and
`.pio/libdeps/testolomew/Adafruit GFX Library` and `Adafruit BusIO`):

    cd ~/Hubba/Beagle/testolomew
    nice -n 15 make -j1            # ./testolomew        (needs /usr/include/X11/Xlib.h: libx11-dev)
    nice -n 15 make -j1 X=0        # ./testolomew-nox    (no X at all: --headless only)
    make check                     # 300 frames headless: exits 0 if frames were drawn and the probe was found;
                                   # then --probe with three files of its own: a place, no fit, a stale one

`make TESTOLOMEW=/path/to/tree` uses a tree elsewhere; `O=` and `BIN=` put the objects and the program
elsewhere (the default is `build/` and `./testolomew` here). The Testolomew tree is only read: nothing is
built or written inside it. A full build is two to four and a half minutes on the PocketBeagle 2, by how busy it is. make does
not notice a changed flag (`SPI_HZ`, `OPT`, `UI_TEXT`): `make clean` first.

## Run

    DISPLAY=:0 ./testolomew [--still] [--probe <file>] [--tty <port>] [--settings <file>] [--type <text>] [--no-grab] [-v]
    ./testolomew --headless <frames> <out.ppm> [--still] [--probe <file>] [--tty <port>] [--settings <file>] [--type <text>] [-v]

| option | |
|---|---|
| (none) | the simulated probe goes slowly round the breadboard (30 s a lap), touching and lifting |
| `--still` | the simulated probe stays where it starts, touching the board at row 6 |
| `--probe <file>` | the simulated probe goes where the real one is: the file is Hubba's `magnet` (`/run/hubba/magnet`; the desktop's launcher `desk/apps/testolomew` gives it). See "The real probe" below. `--tty` wins over it |
| `--tty <port>` | the real ATtiny MMC board on that serial port (115200 8N1) in the simulated probe's place. A port that cannot be opened ends the program with exit code 2; one that says nothing leaves the screen running with "no sensors answering" and a line on stderr after 3 s. Listen-only: the host build's pins have no TX for the link, so nothing is written to the chip. Checked only against a pty fed with frames, never the real board |
| `--settings <file>` | where the menu's settings are kept (default `~/.testolomew-settings`; a headless run keeps none unless given this) |
| `--type <text>` | type this on the firmware's console once it has booted, as a script of Testolomew's `tools/hostsim` does (`\r` is Enter, `\e` Escape), then let 0.3 s go by; may be given several times. `--type ':ui root\r'` opens the Settings menu, `--type ':ui open\r'` Home, `--type ':ui open\r' --type ':ui go Rows\r'` an app: for a picture of a screen from `--headless` |
| `--headless <n> <out.ppm>` | no window: run until the firmware has drawn n frames on a pretend clock (as fast as the machine goes), write the last as a PPM, print what the locator found. Exit code 0 if it drew them and (simulated probe) the fix is within 3 mm of the probe; with `--probe` and no probe in the file, if the firmware finds none either. A screen that does not move (Home) draws no more frames: the run ends after n pretend seconds with the picture written and exit code 1 |
| `--no-grab` | take the keyboard focus but do not grab the keyboard (a desktop's own hot keys keep working) |
| `-v` | the firmware's console output on stderr |

The window is exactly 135 x 160 at 0,0 with no border (override-redirect). Escape, SIGINT and SIGTERM end
it with exit code 0, after saving the settings.

## Controls

| key | control | | mouse | control |
|---|---|---|---|---|
| arrows | nav stick up / down / left / right | | left drag | the joystick, deflected from where the button went down (40 px = hard over) |
| Enter | nav press | | left click | middle half of the window: nav press; nearer an edge: nav that way |
| `a` | A (held 0.6 s: the Settings menu) | | middle button | A, for as long as it is held |
| `b` | B (held 0.6 s: Home; a tap: back) | | right button | B, for as long as it is held |
| `r` | the red button | | wheel | the slider, a twentieth a notch |
| Escape | quit | | | |

Keys and buttons are real presses and releases, so holds work (the X server's auto-repeat is set
"detectable": a held key sends no false releases). A press shorter than 40 ms is held on to 40 ms, the
firmware's own tap length, so a quick tap (or `xdotool key`) is not lost to its 20 ms debounce.

## The real probe (`--probe`)

Hubba keeps its magnet fit in the file `$HUBBA_RUN/magnet`, rewritten whole about 50 times a second: one line,
`X Y Z OK ERROR PX PY HEIGHT MX MY MZ STRENGTH LX LY`. With `--probe <file>` the simulated probe is put where that
line says, every 20 ms, and the firmware's own locator finds it there as it finds the one that moves by itself:
every screen follows the real probe. The firmware is not given the real sensors' readings (its array is
another board's).

- **Where.** The picture the probe is held over is this program's own, so the whole 135 x 160 is laid over the
  whole breadboard the way the firmware's maps draw one (Draw, LEDs): row 1 at the left edge, row 30 at the
  right, rows 1-30 above the channel and 31-60 below, the outer rails at the top and bottom edges. The probe's
  point is `0.5 + 30 * PX / 135` rows along and `25.4 * (1 - 2 * PY / 160)` mm from the channel (+ is the 1-30
  half), `HEIGHT` mm above the board. So a row is 4.5 px of the picture and a hole 8.
- **The lean** is `LX LY` (the file's 13th and 14th numbers: the lean as the picture has it, to its right and
  down it) with `MZ`, turned over if it points down (either pole may be up). Hubba turns the lean by the same
  map that places the pointer, so the drawn probe leans the way the pointer goes whichever way round the panel
  is. (Until 2026-12-12 it was `MX MY MZ` turned the panel's nominal way: on Kevin's panel, which needs the
  pointer mirrored across, the probe was drawn leaning the other way left to right. A file of twelve numbers
  is still read that way.) The point is at PX PY however it leans.
- **No probe**: `OK` 0, a file older than 0.3 s, no file, or a line that is not twelve numbers. The screens then
  say "no magnet", as with the probe taken away.
- `X Y Z`, `ERROR` and `STRENGTH` are not used: the simulated magnet has the strength the locator holds.
- At the start the firmware gets its first 1.9 s (pretend time, before the first frame is shown) with nothing
  near, whatever the file says: it checks its zero in them, and a probe held a little over the panel then was
  taken into the zero and never seen.
- On the desktop the real probe is the mouse as well (`desk/probe.py`), and this window takes the mouse: a
  touch on the glass is also a left click here (a nav press in the middle of the picture, a nav step nearer an
  edge) and a stroke on it a drag of the joystick. Nothing here stops that.

`make check` tries it with files of its own. By hand:

    printf '0 0 0 1 1 60.75 60 5 0 0 1 0\n' > /tmp/magnet    # row 14, the third hole of the 1-30 half, 5 mm up
    touch -t 203701010000 /tmp/magnet                        # dated ahead: nobody is rewriting it, and it is stale in 0.3 s
    ./testolomew --headless 100 /tmp/t.ppm --probe /tmp/magnet

says where the file puts the point and where the firmware has it. With Hubba running, `--probe
/run/hubba/magnet` in the same line says it of the real probe.

## What is set for this size

- The panel is built 135 across by 160 down with `-DLCD_LONG=135 -DLCD_SHORT=160` (the default panel
  block of `src/display/ST7789.h` does not rotate, so its "long" side is simply the width;
  `LCD_PORTRAIT_AT_BOOT` does nothing there).
- The strip of controls along the bottom (`controls / panel` in the menu) is off unless the saved
  settings say on: it takes 30 of the 160 rows and its labels are cut to three letters at this width.
- The frame rate is held to about 30 by slowing the pretend SPI wire (`SPI_HZ` in the Makefile); a whole
  frame is shown at a time, never half of one.
- Between passes of the firmware's loop the program sleeps 2 ms (`LOOP_SLEEP_US` in live.cpp). On the
  PocketBeagle 2 it took 14 to 18 % of one core at 24 to 30 frames a second (5 MB resident), measured while
  the board was busy with other work.
- The text is size 1 (6 x 8 px characters, 22 to a line) where Testolomew has size 2: `UI_TEXT` in the
  Makefile, which puts a header of two lines in front of every source (`build/small.h`: the tree's
  `UiLayout.h`, then that one number changed). The Settings menu shows six items a page where it showed three.
  `make clean; make UI_TEXT=2` is the text as Testolomew has it. The View's small figures (the magnet's
  x y z, the two lines at the bottom) are drawn at half the size, which at 1 is nothing: the Makefile compiles
  the View from a copy (`build/AppView.cpp`) with the one line that says so changed, and stops if Testolomew's
  line is no longer the one it knows.

The apps were laid out for 240 x 240 and are not changed otherwise. At 135 x 160 with the smaller text: the
Settings menu and its help and tweak panes, Rows, Target and LEDs fit (the menu's hint loses its last letter
at the right edge). Calibrate's lines fit but for its prompt: "tap row 15" is drawn at a size 3 of its own on
a panel under 200 px tall and loses the row's number at the right edge, as before (the line under it still
says which hole and which of the twelve). Home is as it was (it was size 1 already): three names are cut to
seven letters. Draw's text fits but its colour wheel still sits on it. Info and the Terminal were size 1
already: their lines run off the right edge. The View fits (its "tap row 15" while calibrating too) but for
its first line, where the magnet's z runs into the point's height at the top right.

## Files

- `live.cpp`: the program. It includes Testolomew's `tools/hostsim/sim.cpp` whole (its simulated world,
  its panel copy) and replaces only its `main()`.
- `xwin.cpp`, `xwin.h`: the window, plain Xlib, in its own file because Xlib's names (`Display` ...)
  collide with the firmware's.
- `Makefile`: the source list and flags of `tools/hostsim/Makefile`, with every object under `build/`, and the
  text size (its two changes to Testolomew's sources as they are compiled: `build/small.h`, `build/AppView.cpp`).
