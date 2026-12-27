# JumperlOS on the panel: plan and status

> **2026-12-18:** the desktop is called **guyghtOS** now and the device the **Guyght Phone** (Kevin). This file keeps its name and its words as they were written.

> **2026-12-12 morning:** the panel has since been seen lit, and Settings, Files and a one-menu bar were added (the Start menu is gone: what starts is in Settings). [HANDOFF.md](HANDOFF.md), "2026-12-12 morning", has what was seen and what was not. The rest of this file is as written overnight.

Asked for by Kevin on 2026-12-11 at 23:41, to be worked through overnight. This file is the
plan, the list of calls made without him, and the running status. `HANDOFF.md` has the
board's history; `desk/README.md` says how the desktop works.

## Status

As of 01:00 on 2026-12-12. "Checked" says how, and against what.
[jumperlos-night.png](jumperlos-night.png) is a sheet of grabs: both skins, the keyboard,
the diagnostics, and the start as rehearsed on the board.

| # | Piece | State | Checked |
|---|-------|-------|---------|
| 1 | Probe feed out of Hubba | done, running on the board | `check_desk` on the Mac and the board: a made-up magnet over made-up sensors arrives on the socket at the right mm. No real sensor |
| 2 | Probe as the mouse | done, running on the board | `python3 desk/probe.py` (its own check); on the board a pretend probe (`desk/fake_probe.py`) hovered, tapped and double-tapped: the terminal opened. No real magnet |
| 3 | On-screen keyboard | done, running on the board | typed into the terminal with it on a test screen, both skins: letters, Shift, digits, punctuation, Enter, Ctrl then c. Tab, Esc and the arrows not tried |
| 4 | Tall menu bar, Jumperless logo | done, running on the board | X screen and Hubba's own picture grabbed from the live board |
| 5 | Light skin | done, not switched on (Special → Go Light) | on a test screen on the board: the list, each app, the back arrow, the keyboard (letters, digits, punctuation, Ctrl-C), Settings, both switches between skins |
| 6 | Diagnostics app | done, on the board | its own check (`python3 desk/diag.py --check`); all four pages in both skins on a test screen; on the real desktop started from its icon, the Magnets page showing a pretend probe |
| 7 | Boot: zoom animation, loading logo | done, on the board | two real restarts by Hubba's log (pictures from 5 s to 25 s, then the desktop); a rehearsal on the board with the picture grabbed through every stage; the Mac's model. Not seen on the LEDs |
| 8 | Strain gauges, buttons, analog inputs | plan only (below) | |

**What cannot be checked tonight:** no TMAG sensor answers (0 of 16 at 23:41 and still at 00:58; the code
cannot tell "not wired" from "wired and silent"). Everything about the probe is proven
against the software sensors and a pretend feed only. Which way the sensor frame lies on
the display, and the height at which the probe touches the glass, need a real magnet.

**The panel could not be looked at.** At 23:51 the desk camera showed the panel lying face
down and the four sensor boards off it, on the bench, being wired. So nothing below was
seen on the LEDs: pictures are grabs of the X screen and of the picture Hubba holds. And
the sensor places in `tmag_pins.h` were measured with the boards lying on the panel before
they came off: **they must be measured again once the boards are fixed down.**

**What went wrong on the way (00:11):** a test double-click meant for the test screen's
terminal landed on its Hubba icon, whose script removed the real `/run/hubba/desk`. The
real panel showed Hubba's patterns at the saved brightness for about a minute before I
saw it and put the desktop back. The script now honours the test folder.

## What was asked

1. The magnetometer probe as the mouse, with an on-screen keyboard. More buttons and
   analog inputs come later; for now the probe is the only control.
2. The menu bar at its original height, with the Jumperless logo in place of the apple.
3. A Light Phone (LightOS) skin, as a bit, with Jumperless colour in it.
4. A diagnostics app: everything the board knows about itself, live.
5. A JumperlOS boot screen: the logo loads across the screen as the loading bar, and the
   zoom boot animation from JumperlOS.
6. Strain gauges, later.

## The pieces

### 1. Probe feed (Hubba, C++)

Hubba already fits the magnet on its own thread (`fit.cpp`). New: fifty times a second,
while any sensor answers, the main loop sends the fit as one line to the input socket
`/run/hubba/input`, the same socket the Mac's mouse lines go to:

    f X Y Z OK ERROR    mm from the panel's middle seen from the front, z out of the display;
                        OK is 1 while the fit holds, 0 for "no magnet" or "no fit";
                        ERROR is the fit's own error bar, mm

Nothing else about the probe lives in Hubba, so tuning never needs a Hubba restart.
A pretend probe is any program that writes `f` lines to that socket (`desk/fake_probe.py`;
from the Mac, `hid f ...` through the existing serial path).

### 2. Probe as the mouse (`desk/probe.py`, used by `deskd.py`)

- **Where:** the pointer goes to the pixel under the magnet. The picture is 135 x 160 at
  1.25 mm a pixel; the long side of the panel is the picture's height. Two unknown signs
  remain (which end is the top, which side is the left): setting `probe_flip` = `none`,
  `x`, `y` or `xy`.
- **Steadying:** an average that follows fast moves at once and holds still against
  jitter (`probe_smooth`). A fit lost for under 0.3 s keeps the pointer where it was.
- **Click:** the probe has no button, so the press is the height. Below `probe_touch` mm
  the left button is down; above `probe_touch + probe_lift` it is up again. This is how
  Testolomew's tracker defines a touch. A second way that needs no height at all is on
  by default too: hold still for `probe_dwell` seconds and that is a click.
- **While Hubba's patterns have the panel:** a tap is the next pattern, a touch held a
  second brings the desktop back.
- Settings are read from `~/.hubba-desk` again whenever that file changes: no restart.
- `deskd.py` writes what it makes of the probe to `/run/hubba/pointer` (mm, pixel,
  touching) for the diagnostics app.

### 3. On-screen keyboard (`deskd.py`)

Drawn by the input program itself, in a window that never takes the keyboard focus, so
what is typed goes to the app. Ten keys across at 13 pixels, four rows: letters, then a
second layer with digits and punctuation; Shift and Ctrl latch for one key; Esc, Tab,
arrows. A small tab in the bottom corner, always on top, opens and closes it. The
terminal becomes 24 x 8 characters so both fit.

### 4. Menu bar and logo (mlvwm)

The bar goes back to mlvwm's own 20 pixels with a larger font. The apple is replaced by
the round Jumperless mark (`Jumperless-docs/docs/assets/ColorJumpLogo`), the only one of
the three logos that reads at 16 pixels. Everything placed under the old 12-pixel bar
moves down (icons, terminal, clock, eyes).

### 5. Light skin (`skin=light` in `~/.hubba-desk`)

- Black screen, white text, no icons: the apps are a list of words, a tap starts one.
- A thin status line on top: the time (JumperlOS, while the board's clock is unset), and
  where the phone shows its battery, the board's temperature. Under an app the line shows
  a back arrow and the app's name; a tap on it closes the app.
- Apps fill the screen under that line; no title bars, no window manager look.
- The colour is Jumperless's: the rainbow of the logo as a rule under the status line and
  on the word under the pointer, and the round mark at the foot of the list.
- The keyboard in this skin is white letters on black with no key outlines.
- Switching skins: the Start menu in the Mac skin, a Settings entry in the Light one
  (the desktop restarts, a second or two).
- Font: the board already has a scalable Helvetica lookalike (URW Nimbus Sans, through
  X's own font list). If it renders badly at this size the fixed fonts stand in.

### 6. Diagnostics app (`desk/apps/diagnostics`, python-xlib)

Pages, changed by a tap on the page name or the arrow keys:

- **System:** each core's load, memory, swap, both temperatures, uptime, disk, addresses.
- **Panel:** frames and scan passes a second, data rate, ring, park, encode and load
  times, the brightness in force (read from `/tmp/hubba-status`, which Hubba will write
  once a second instead of every two).
- **Magnets:** the sixteen sensors where they sit, each one's field; the fit in mm with
  its error bar; the pointer's pixel and whether it is touching. This is the page for
  settling `probe_flip` and `probe_touch` with a real magnet.
- **About:** board, kernel, what is running.

It only costs anything while it is open.

### 7. Boot (Hubba, C++, with pictures made on the Mac)

Hubba has the panel 5 s into the board's start; the desktop is there, painted, at 25 s.
Until tonight those seconds showed Hubba's boot-cycle pattern at the saved brightness. New:

1. The JumperlOS zoom: the round mark grows from a dot and flies past, as on the
   Jumperless at power-on. JumperlOS's own frames are 32 x 21; these are drawn again from
   the full-size logo at the panel's resolution, on the same curve.
2. The loading screen: the JUMPERLESS wordmark logo (`NewRGBlogos/lentV63colorblack`),
   dim, filling with its colour from left to right as the start goes on, "JumperlOS"
   under it. It runs on the time the last start took and completes when the desktop is
   ready.
3. The desktop.

- `desk/boot.py` on the Mac makes `desk/boot.bin` (the frames and the picture).
- Shown only in the first minute after the board starts and only if the file is there:
  delete the file to have the old start back.
- Both go through the desktop's brightness budget (level 4096 at low gain), so the start
  is dimmer on the supply than it is now. The saved settings are not touched.

### 8. Later: strain gauges, buttons, analog inputs (nothing built tonight)

On hand (`~/Documents/Parts/INVENTORY.md`): BF350-3AA gauges (10), HX711 24-bit bridge
ADC modules (10), 50 kg half-bridge load cells (4), ALPS HSFPAR004A force sensors (4),
ADS1191 (2).

- HX711s can share one clock line and give each a data line, the same trick as the
  TMAGs. Risk: a clock held high over 60 µs puts the chip to sleep, and a Linux thread can
  be put aside for longer; a bad reading must be noticed and dropped.
- **Pin budget**, from `board/link.h`, `wiring.py` and `tmag_pins.h`:

  | Header | State |
  |---|---|
  | P1 | Full. The sensors have 17 lines; P1.08, P1.34 and P1.35 are the next button and the encoder; P1.19 and P1.21 are the only free analog inputs and are the pot and the meter's probe B; P1.09 and P1.11 are the USB host port; P1.29 is kept for the board's boot entry |
  | P2 | The panel has 14 lines, the encoder push and back button 2. **Ten pins are in no table: P2.01, 03, 05, 07, 09, 11, 25, 27, 29, 31.** By BeagleBoard's layout these are a PWM pin, a GPIO, a UART, an I2C bus and an SPI bus. Not yet tried on this board (`probe/pins_p1.py` did that for P1 and can do it for these) |

  So: four HX711s on one clock and four data lines fit on P2 with five pins to spare
  for buttons. More analog inputs than the two on P1 need an ADC chip on P2's I2C or SPI
  pins, or the pot and probe B give up theirs.
- Buttons and analog inputs become more lines in `deskd.py`'s input map.
- Questions for Kevin: how many gauges and where on the frame; what they do (a press
  anywhere as the click, replacing the height?); which buttons.

## Questions for Kevin

1. **Holding the probe still for 1.2 s is a click** (`probe_dwell`), on by default so the
   probe can click before the touch height is measured. It also means a probe resting
   over the Hubba word or icon starts Hubba's patterns, which are at the saved brightness
   (level 8192, gain high), with nobody having meant it. Keep it on until the touch
   works, or off from the start (`desk/set probe_dwell 0`)?
2. Strain gauges: how many, where, and what they do (section 8).
3. Docker and containerd take much of the 25 s to the desktop. Switch them off?

## Calls made without Kevin (say if any is wrong)

1. The probe's click is height or holding still, since the probe is the only control.
2. The zoom plays first, then the loading logo; the other order is a small change.
3. The Light skin replaces the window manager's look entirely instead of recolouring the
   Mac one.
4. The menu-bar icon is the round mark; the wordmark logos are used only at boot.
5. This plan is a file here, beside `HANDOFF.md`, not a shared document.
6. The zoom is drawn again from the full-size logo on JumperlOS's curve; its own frames
   are 32 x 21 and would be blocks at this size.
7. The mark's colours are the seven of the picture Kevin pasted; the file on the docs
   site has nine paler ones.
8. An icon starts on a second click however long after the first, so two taps of the
   probe open it.
9. The desktop is shown only once it is painted: the loading picture stays some four
   seconds longer than the bare X screen used to take.
10. The Light skin's status line says JumperlOS where the time would be, because the
    board has no clock that survives being off and no network to set it from.
11. `/tmp/hubba-status` is written every second, not every two (the diagnostics read it).
12. A fit whose own error bar is over 10 mm does not move the pointer (`probe_error`).

## Order of work, and what it does to the panel

1. Desktop-side work (2 to 6) on a second, unseen X server on the board; the panel keeps
   showing the present desktop.
2. Hubba-side work (1 and 7) checked on the Mac's model of the board first, then one
   Hubba restart on the board. A restart shows the boot pattern at the saved brightness
   for a moment; piece 7 removes that for good.
3. Two reboots at the end, read from Hubba's log: the camera could not see the panel.

## To do with the sensors wired (in this order)

1. Fix the boards down, then measure their places again (`tmag_pins.h`).
2. `watch -n 0.5 cat /run/hubba/tmag`, or the Diagnostics app's Magnets page: all sixteen
   answering.
3. **Keep the magnet away while Hubba starts** (the zoom plays then): each sensor takes its
   zero in its first half second. For a new zero at any time, magnet away:
   `sudo touch ~/Hubba/Beagle/data/zero`.
4. **The panel's own currents.** With no magnet near, the fit line (`cat /tmp/hubba-status`,
   or the Magnets page) should stay "no magnet" while the picture changes from the dim
   desktop to a bright pattern. If the LEDs' current reads as a magnet, a phantom that
   holds still would click by dwell: say so and the zero or the threshold gets rethought.
5. A magnet over the panel, Magnets page open: does the pointer go where the magnet is?
   If it is mirrored, `desk/set probe_flip x` (or `y`, `xy`). If it is somewhere else
   altogether, the sensors' turns or places are wrong, not the flip.
6. The probe resting on the glass: read z, then `desk/set probe_touch <z + 2>`.
7. Then `desk/set probe_dwell 0` if the touch is enough.
