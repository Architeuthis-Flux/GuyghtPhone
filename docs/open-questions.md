# What is not known

Read this before you copy anything that carries current. It's the list of what I never wrote down, measured or
tried on the device.

These are the gaps that matter if you're copying it, collected from my working notes on 2026-12-27. "Not seen"
means the code or the wiring exists and nobody has watched it work on the device.

## Hardware

- **Panel current.** I never measured what the panel draws at full white. Don't find out on a battery.
- **The relay coils.** 25 ohm and 120 mA are datasheet figures from memory, and I never measured either. Every
  series resistor value for the clickers rests on them, and I didn't write down which value is fitted on either
  relay.
- **The LED noods on the relays.** One is wired to each relay and flashes with its clicks. I didn't write down
  whether they sit across the coils or on the contacts, or through what resistor.
- **The clickers' transistor.** My notes say BC337, and a photo of the unit shows a 2N3904. The base resistor is
  680 ohm on three pages and 1 k on two.
- **The cell.** The drawings say "cells", and my notes have one 3.7 V 10 Ah pouch, two pouches and two 18650s at
  different dates. Measure yours.
- **The fuse.** It's drawn in the cell's positive lead. Whether it's actually fitted isn't recorded anywhere.
- **The battery cutoff switch.** It's fitted (a photo shows it) and it isn't on any drawing. These guides put it
  in the lead to the board's battery pin because that's how I described it, and I haven't traced it.
- **Series resistors in the panel lines.** The wiring page recommends them. Whether this unit has them isn't
  recorded.
- **The cell tap's resistors.** They're down as "two equal resistors", and 100 k each only shows up in an older
  plan.
- **Trackball "right" line** flickers at some rests, and I haven't found the cause. I moved the drum's middle leg
  and the ball's press to new pins, and the software's pin test hasn't been run on them since.
- **The power button and the bank board's key.** It isn't recorded whether the case button still also presses
  the bank's own button now that the board has moved onto the cell.
- **A 1.5 F supercapacitor** across the battery cured restarts for a day. Whether it stayed in after the MOSFET
  switch went in isn't recorded.
- **Sensor numbering against the photo:** there are two possibilities, and I haven't traced a wire to settle it.

## Software and behaviour

- **Not seen on the device:** sleeping by itself after the idle time; turning itself off by itself; waking by
  being picked up, in a hand; the eight-second hard cut; the low-battery cut (`cells_low`, off unless set); the
  menu's Power off row (seen on a hidden screen only).
- **Help** (the app, the A-and-B press, the pages) was added the night I wrote this, and at that point only its
  checks had run it.
- **The clicks' lengths.** I picked "Softer" at 3 ms by ear. I hadn't heard "Soft" at 12 ms yet when I wrote
  this. Both will change as the cells run down.
- **A full charge and a full run-down** in the case: I haven't timed either.
- **The draw while asleep:** I've never measured it.
- **Whether the picture always comes back whole after a sleep:** I don't know yet. If it doesn't, holding a
  button five seconds sets the LED chips up again.
- **The rename script** (`guyghtphone.sh --go`): its root part hasn't been run.
- **From a blank card in one sitting:** never done. I didn't record which Debian image file the card began as.
- **Windows:** the USB side was written for it and never tried on it.
- **One check** (`check_desk`, the wand's light) fails about once in several runs on the loaded board and
  passes on the second try. I haven't looked into it.

## Licences

**This repo's own work is under three licences, by kind of work. They're the same three as Jumperless** (I chose
them on 2026-12-29). The full texts are in [LICENSE](../LICENSE).

- **The code: the MIT License.** The programs and scripts, wherever they sit: `Beagle/`, `src/`, `tools/`,
  `test/`, `scripts/`, `site/`, `media/make/`, and the scripts that draw the wiring pages. Use it for anything;
  keep the copyright line and the licence text with a copy.
- **The hardware: CERN-OHL-W v2**, the weakly reciprocal one of CERN's three. The case's files in `mech/`, and
  the wiring pages and drawings. You can make it, change it and sell it. Whoever passes on a changed design, or a
  thing made from one, shares the changed files under the same licence.
- **The guides, pictures and films: CC BY 4.0.** `docs/`, the README files, and what is in `media/` and
  `docs/pictures/`. Use and change them for anything, and say where they came from.

Three parts are made from other people's work, which isn't mine to give away, so they keep their licences:

- **Semi** (`Beagle/semi/`) follows the code of Brandon Li's SemiSim in places and says so in its source: all of
  it is under SemiSim's licence, the GNU GPL version 3 (`Beagle/semi/examples/his/LICENSE.txt`). The example
  files in `Beagle/semi/examples/` were made by Semi itself; SemiSim's own example files aren't in this repo.
- **Circuit** (`Beagle/circuit/`) is made from Paul Falstad's circuit simulator: some of its parts follow his
  code, and it reads and writes his files. All of it is under his licence, the GNU GPL version 2 or later
  (`Beagle/circuit/examples/09 Falstad's own/COPYING`). That folder holds example circuits from his simulator as
  they are.
- **The Mac skin's window manager**, mlvwm, is here as its own sources under its own terms
  (`Beagle/desk/mlvwm-src`).

- **Testolomew**, which the build needs beside this repo, is a separate repo. The build wants its `v6-body` branch.
