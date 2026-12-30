# What is not known

Read this before you copy anything that carries current. It is the honest list: not what is wrong with the
device, but what nobody wrote down, measured or tried.

A hand-built one-off has gaps in its record. These are the ones that matter to anyone copying it, collected
from the working notes on 2026-12-27. "Not seen" means the code or the wiring exists but nobody watched it work
on the device.

## Hardware

- **Panel current.** What the panel draws at full white was never measured. Do not find out on a battery.
- **The relay coils.** 25 ohm and 120 mA are datasheet figures from memory, not measurements. Every series
  resistor value for the clickers rests on them, and which value is fitted on either relay was not written down.
- **The LED noods on the relays.** One is wired to each relay and flashes with its clicks. Whether they sit
  across the coils or on the contacts, and through what resistor, was not written down.
- **The clickers' transistor.** The notes say BC337; a photo of the unit shows a 2N3904. The base resistor is
  680 ohm on three pages and 1 k on two.
- **The cell.** The drawings say "cells"; the notes have one 3.7 V 10 Ah pouch, two pouches and two 18650s at
  different dates. Measure yours.
- **The fuse.** Drawn in the cell's positive lead; whether it is fitted was asked and not answered.
- **The battery cutoff switch.** Fitted (a photo shows it) and on no drawing. This guide places it in the lead
  to the board's battery pin from the builder's description; it has not been traced.
- **Series resistors in the panel lines.** Recommended on the wiring page; whether fitted is not recorded.
- **The cell tap's resistors.** "Two equal resistors"; 100 k each appears only in an older plan.
- **Trackball "right" line** flickers at some rests. Cause not found. The drum's middle leg and the ball's press
  were moved to new pins by the builder's word and not re-checked by the software's pin test.
- **The power button and the bank board's key.** Whether the case button still also presses the bank's own
  button was not said after the board moved onto the cell.
- **A 1.5 F supercapacitor** across the battery cured restarts for a day; whether it stayed after the MOSFET
  switch went in is not recorded.
- **Sensor numbering against the photo:** two possibilities; no wire was traced.

## Software and behaviour

- **Not seen on the device:** sleeping by itself after the idle time; turning itself off by itself; waking by
  being picked up, in a hand; the eight-second hard cut; the low-battery cut (`cells_low`, off unless set); the
  menu's Power off row (seen on a hidden screen only).
- **Help** (the app, the A-and-B press, the pages) was added the night this was written and had been run only
  by its checks.
- **The clicks' lengths.** "Softer" at 3 ms was chosen by ear; "Soft" at 12 ms was not heard before this was
  written. Both will change as the cells run down.
- **A full charge and a full run-down** in the case: not timed.
- **The draw while asleep:** never measured.
- **Whether the picture always comes back whole after a sleep:** not known. Holding a button five seconds sets
  the LED chips up again if it does not.
- **The rename script** (`guyghtphone.sh --go`): its root part has not been run.
- **From a blank card in one sitting:** never done. Which Debian image file the card began as is not recorded.
- **Windows:** the USB side was written for it and never tried.
- **One check** (`check_desk`, the wand's light) fails about once in several runs on the loaded board and
  passes at the second try. Not looked into.

## Licences

**This repo's own work is under three licences, by kind of work: the same three as Jumperless** (Kevin's choice,
2026-12-29). The full texts are in [LICENSE](../LICENSE).

- **The code: the MIT License.** The programs and scripts, wherever they sit: `Beagle/`, `src/`, `tools/`,
  `test/`, `scripts/`, `site/`, `media/make/`, and the scripts that draw the wiring pages. Use it for anything;
  keep the copyright line and the licence text with a copy.
- **The hardware: CERN-OHL-W v2**, the weakly reciprocal one of CERN's three. The case's files in `mech/`, and
  the wiring pages and drawings. Make it, change it, sell it; whoever passes on a changed design, or a thing made
  from one, shares the changed files under the same licence.
- **The guides, pictures and films: CC BY 4.0.** `docs/`, the README files, and what is in `media/` and
  `docs/pictures/`. Use and change them for anything; say where they came from.

Three parts are made from other people's work, which is not this repo's to give away. They keep their licences:

- **Semi** (`Beagle/semi/`) follows the code of Brandon Li's SemiSim in places and says so in its source: all of
  it is under SemiSim's licence, the GNU GPL version 3 (`Beagle/semi/examples/his/LICENSE.txt`). The example
  files in `Beagle/semi/examples/` were made by Semi itself; SemiSim's own example files are not in this repo.
- **Circuit** (`Beagle/circuit/`) is made from Paul Falstad's circuit simulator: some of its parts follow his
  code, and it reads and writes his files. All of it is under his licence, the GNU GPL version 2 or later
  (`Beagle/circuit/examples/09 Falstad's own/COPYING`). That folder holds example circuits from his simulator as
  they are.
- **The Mac skin's window manager**, mlvwm, is here as its own sources under its own terms
  (`Beagle/desk/mlvwm-src`).

- **Testolomew**, which the build needs beside this repo, is a separate repo.
