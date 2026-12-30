# Build one: the hardware

**Who this is for.** You have one of the panels, a soldering iron you trust, and you want the whole handheld:
the computer, the wand, the controls, the clicks and a battery.

**What you end up with.** A panel with a PocketBeagle 2, sixteen sensor boards, two relays, a power bank board
and about two hundred hand-soldered wires on its back, in a printed case. Then
[the software](build-software.md) makes it a Guyght Phone.

**How long it takes.** Nobody knows. It has been built exactly once, over seventeen days of December on one
workbench, and the wiring diagram was written after the wires. You will be quicker, because you have the
diagram.

**The quick way, if you only want light out of the panel today:** the microcontroller build
([rp2350-build.md](rp2350-build.md)). One RP2350 board, twenty wires, no Linux. The handheld below adds a
computer, a pointer, controls and a battery.

Everything here is the device as it stood on 2026-12-27, taken from the program's own pin tables and the wiring
pages they generate. It is one hand-wired unit, not a kit: where something was never measured or never seen
working, this page says so, and [open-questions.md](open-questions.md) collects those in one list. Read that
list before you copy anything that carries current.

<img src="../media/inside.jpg" width="420" alt="The inside of the case: a computer board, a battery wrapped in tape, and wires everywhere">

*Where this page is going: the inside of the one that exists.*

## The steps

1. [Get to know the panel](#1-get-to-know-the-panel)
2. [Wire the computer to the panel](#2-wire-the-computer-to-the-panel)
3. [The sensors](#3-the-sensors)
4. [The controls](#4-the-controls)
5. [The clickers](#5-the-clickers)
6. [Power](#6-power)
7. [The case's USB-C socket](#7-the-cases-usb-c-socket)
8. [The case](#8-the-case)
9. [Before you power it](#9-before-you-power-it)

**The drawings.** The pin tables in the code draw their own pages; open these beside this text:

| Page | What it shows |
|---|---|
| [wiring-guide.html](../Beagle/wiring-guide.html) | every wire of the device on one drawing |
| [wiring.html](../Beagle/wiring.html) | both headers of the PocketBeagle 2, every pin |
| [tmag-wiring.html](../Beagle/tmag-wiring.html) | the sixteen sensors, pad by pad |
| [controls-wiring.html](../Beagle/controls-wiring.html) | drum, trackball, buttons, tilt sensor |
| [usb-guide.html](../Beagle/usb-guide.html) | the case's USB-C socket and the charge cable |
| [mosfet-switch.html](../Beagle/mosfet-switch.html) | the panel's supply switch |
| [power-guide.html](../Beagle/power-guide.html) | section 4 only: the clicker relays' driver (the rest is a plan that was not built) |

## What you need

| Part | Qty | Used for |
|---|---|---|
| LED panel, 160 x 135, P1.25 (PCB `C-H1.25F1010M6227D160135PV01.3`) | 1 | the display, used upright as 135 x 160 |
| PocketBeagle 2 | 1 | the computer |
| FPC-40 breakout board (0.5 mm / 1.0 mm) | 2 | one under each header: P2 (panel, controls), P1 (sensors) |
| Ribbon wire | 20 wires | panel connector to the P2 breakout |
| TMAG5273 Hall sensor on small breakout boards, four address variants (A, B, C, D) | 16 | tracking the wand |
| Magnet on a stick | 1 | the wand |
| Panasonic EVQVYA001 | 1 | the drum (a clicky edge encoder with a push) |
| Trackball breakout (Hall type, with four lights) | 1 | pointer without the wand |
| Push buttons | 2 | A and B (this unit's came out of a 1993 Jeep Grand Cherokee radio) |
| Potentiometer | 1 | brightness knob (this unit's pops in and out of the case) |
| Push button | 1 | power |
| MPU-9250 module ("MPU-92/65") | 1 | tilt and shake |
| Songle SRD-03VDC-SL-C relay | 2 | haptic clickers |
| LED nood (flexible LED filament) | 2 | one wired to each relay, blue on the soft one and pink on the main one; they flash with the clicks |
| NPN transistor, 1N4148, 680 ohm, 10 k, series resistor | per clicker | relay driver |
| FDN340P P-MOSFET, NPN, 100 k, 2.2 uF, 10 k, 1 k, 10 k | 1 set | panel supply switch |
| Power bank board MX-B5-SW6201-V1.2 with a 3.7 V 10 Ah pouch cell | 1 | battery and charger |
| Fuse, 5 A | 1 | in the cell's positive lead |
| USB-C socket breakout | 1 | on the case: charging and the computer link |
| USB cables to cut | 2 | header data cable, bank charge cable |
| 5.1 k x 2, 12 k x 1 | | USB-C CC resistors |
| 1 k x 5, two equal resistors | | control lines, cell voltage tap |
| Slide switch | 1 | battery cutoff to the computer |

## 1. Get to know the panel

- 50 MBI5353GFN LED drivers (48-channel PWM with frame memory), 74HC245 input buffers, 74HC138 row decoders,
  MBI5908 row switches. Five bands of 27 rows, one DATA line a band, ten chips (160 columns) a band.
- Connector: FPC-26, 1 mm pitch. Odd tails are signals; 26 is CTRL; even tails 10 to 24 are ground. Tails 2, 4,
  6, 8 (CS, SPCK, MOSI, MISO) stay unconnected.
- Supply: about 4.2 V. The first switch-on was done from a bench supply limited to 0.3 A, then 2 A. At 5 V the
  input buffers want 3.5 V for a high, which 3.3 V logic does not give: run it near 4.2 V with 3.3 V signals,
  no level shifter.
- CTRL must be held low. High takes the blue out; floating drifts.
- **Do not run a full bright picture.** What the panel draws at full white was never measured. One night at a
  high level with the drivers' gain high, on a large supply, left a panel dark for good. On the battery a bright
  full picture sags the cells and the computer restarts. Everything built in keeps most pixels dark.
- A powered panel with nothing driving its inputs draws a lot of current, and a computer driving an unpowered
  panel feeds it through its pins. The supply switch below exists for both reasons.

## 2. Wire the computer to the panel

<img src="../media/day-one.jpg" width="480" alt="The back of the panel on a workbench: a rainbow ribbon runs from its connector to a small green breakout board">

*The panel's back early on: a ribbon from its connector to a breakout board.*

All on the P2 header, 3.3 V, no level shifting. "Right n" on the wiring pages is the P2 breakout's pad n.

| Signal | Panel tail | Header pin | Driven by |
|---|---|---|---|
| DATA1 (top band) | 1 | P2.02 | PRU0 |
| DATA2 | 3 | P2.04 | PRU0 |
| DATA3 | 5 | P2.06 | PRU0 |
| DATA4 | 7 | P2.08 | PRU0 |
| DATA5 | 9 | P2.20 | PRU0 |
| DCLK | 21 | P2.24 | PRU0 |
| LAT | 23 | P2.35 | PRU0 |
| GCLK | 25 | P2.34 | PRU1 |
| A, B, C, D, E (row address) | 11, 13, 15, 17, 19 | P2.17, P2.18, P2.22, P2.28, P2.32 | PRU1 |
| CTRL | 26 | P2.36 | plain GPIO, held low |
| Ground | 10, 22 | P2.15, P2.21 | |

PRU0 writes the five DATA lines and DCLK as one byte; PRU1 runs GCLK and the row address. Data goes out at
19.2 Mbit/s, GCLK at 25 MHz. Series resistors of 100 to 220 ohm in the panel lines are a good idea; whether this
unit has them was not recorded.

Rules for the headers: 3.3 V only on signal pins; nothing on a pin while the board is off; every part takes its
3.3 V from P1.14 or P2.23. No signal wire ever on P1.01, P1.03, P1.05, P1.07, P1.09, P1.11, P1.17, P1.18,
P1.24, P2.12, P2.13, P2.16, P2.26.

## 3. The sensors

<img src="../media/back-sensors.jpg" width="480" alt="The back of the panel: a small computer board in the middle and many hand-soldered wires going out to small sensor boards on a grid of holes">

*The sensors on their boards behind the panel, with the computer between them.*

Sixteen TMAG5273 behind the panel, in two rows of eight, on boards with a 2.54 mm hole grid.

- I2C by hand on plain GPIO at 50 kHz: **one clock for all sixteen, a data line each.** That way every sensor
  answers at its factory address (0x35, 0x22, 0x78, 0x44 for the A, B, C, D parts) and no address has to be
  programmed.
- Clock P1.02, supply P1.14 (3.3 V; the part's limit is 3.6 V), ground P1.16. Each sensor: pin 1 SCL, 2 GND,
  3 TEST to GND, 4 VCC, 5 INT to GND, 6 SDA. No pull-up resistors: the pads' own are used.
- Data lines, sensor 1 to 16: P1.04, P1.06, P1.10, P1.12, P1.13, P1.20, P1.23, P1.25, P1.26, P1.28, P1.30,
  P1.27, P1.31, P1.32, P1.33, P1.36.
- Where each sits (mm from the panel's middle, seen from the back in mirror image) is the table `PLACE` in
  [tmag_pins.h](../Beagle/tmag_pins.h). Calibrate, in Settings, measures the rest.
- The P1 breakout is fitted so that the wires land on the side marked "FPC-40P 1.0MM", which faces away from the
  PocketBeagle. The other way round the sensors' supply pad is P1.24, which is 5 V.
- The wand is a magnet on a stick. There is no sensor in its holder: the sixteen feel it there, and Settings,
  Magnets, "Probe holder" teaches the panel what that looks like.

This spends seventeen pins and a processor core on the pointer. The [roadmap](roadmap.md) has the plan that
replaces it.

## 4. The controls

Every control is a switch to ground on a plain GPIO with the pad's own pull-up. Five lines have 1 k in series
(the pins the board itself drives until the program starts).

| Control | Pin | Series |
|---|---|---|
| Drum A, B | P1.34, P1.35 | |
| Drum C (middle leg), held low by its pin | P1.08 | |
| Drum's push | P2.29 | 1 k |
| Trackball up, down, left | P2.03, P2.05, P2.07 | |
| Trackball right | P2.25 | 1 k |
| Trackball press | P1.29 | 1 k |
| A | P2.01 | 1 k |
| B | P2.27 | 1 k |
| Tilt SCL, SDA (I2C by hand, 0x68 or 0x69) | P2.09, P2.11 | |
| Knob wiper (ends on 3.3 V and ground) | P1.19, analog input 0 | |
| Power button, to ground | P2.12 | |

- **The drum has no common leg.** At every detent two of its three legs are joined (B-C, A-C, A-B). C is held
  low by a pin; for A-B the program drives A low for five microseconds and looks at B. A quadrature decoder
  reads this part as one click for three detents.
- **The trackball's four lines change level once a step** (Hall switches). Which line is which way depends on
  how it sits in the case: Settings, Controls, "Ball set-up" learns it. Feed it 3.3 V only. Its four lights are
  bridged to its own outputs. On this unit the "right" line flickers at some rests; the cause was not found.
- **Never more than 3.3 V on P1.19 or P1.21.** Only analog inputs 0 and 1 are ever read; the other analog
  inputs share pins with the sensors, LAT and CTRL.
- The trackball's switches feel the wand's magnet: its steps are not counted while the wand is moving near.

## 5. The clickers

<img src="../media/cutoff-switch.jpg" width="360" alt="Two blue relays under a tangle of wires, with a transistor and resistors soldered on top">

*The two relays, with their drivers soldered on top.*

Two 3 V relays, used only for the sound and the kick of the armature. The desktop picks which one plays each
kind of click (Settings, Clicks). Each relay also has an LED nood wired to it, blue on the soft one and pink on
the main one, which flashes when it clicks. How the noods are wired is not on a drawing yet.

Each relay has its own driver. **A header pin never drives a coil itself:** the coil wants about 120 mA, and
the first coil wired straight to a pin held that pin low.

| Part | Value | Where |
|---|---|---|
| Rs | 2.5 ohm (main clicker) | cell + to the coil |
| D1 | 1N4148 | across the coil, band to + |
| Q | NPN (the notes say BC337; a photo of this unit shows a 2N3904) | collector to the coil, emitter to ground |
| R3 | 680 ohm | pin to base |
| R4 | 10 k | pin to ground |

Main clicker: P2.30. Soft clicker: P2.19, the same circuit with a larger Rs (4.7 ohm still pulls in down to
3.0 V on the cells; 10 ohm is softer and stops under about 3.45 V). Those Rs figures come from a 25 ohm coil
taken from the datasheet, not measured, and which value is on this unit was not written down. Mount the relays
away from the sensors. No stretch of a click holds a coil longer than 60 ms.

## 6. Power

```
cell + --[fuse 5 A]--+--[cutoff switch]-- P2.14 (the board's battery pin)
                     +--[MOSFET switch]--- panel +
                     +-- Rs -- relay coils
                     +-- R -- P1.21 -- R -- ground      (cell voltage tap)
cell - --------------+-- panel -, P2.15, everything's ground
bank board: cell on its B+ / B-, its USB-C fed from the case socket (charging)
```

- **The computer runs from the cell itself**, on its battery pin P2.14. That pin comes on at 3.2 V, lets go at
  2.9 V and refuses more than 4.6 V. The power bank board's 5 V output goes nowhere: its only job is charging.
- **Battery cutoff switch:** a small slide switch in the lead to P2.14. With the cell connected the board is live
  even with every cable out, so this is the only way to take power off a board that answers nothing (apart from
  an eight-second hold of the power button). It is on no drawing yet; a photo shows it beside the relays.
- **Panel supply switch:** an FDN340P P-MOSFET, source on cell +, drain on panel +. 100 k gate to source,
  2.2 uF gate to drain (a slow start), 10 k from the gate to an NPN's collector, emitter to ground, 1 k from
  P2.33 to the base, 10 k base to ground. Measured at switch-on: the rail goes from 4.02 V to 3.92 V over 30 ms.
  A relay in the same place pulled it to 2.4 V and restarted the computer. Panel minus goes straight to cell
  minus, never through a header pin.
- **Cell voltage tap:** two equal resistors from cell + to ground, the middle on P1.21. The software's scale is
  the setting `battery_times` (2.05 on this unit, set against a meter at two voltages).
- **Power button:** P2.12 to ground. What it does is in the [user guide](user-guide.md).

## 7. The case's USB-C socket

| Socket pad | Goes to |
|---|---|
| VBUS, red | the bank's charge cable's red, and a thin wire to P1.05 |
| CC1, CC2 | 5.1 k each to the socket's ground, not joined |
| GND, black | the charge cable's black, and P1.15 |
| D+, green | P1.11 |
| D-, white | P1.09 |

- The 12 k from the charge cable's CC wire to its red makes the bank board charge at its full rate.
- **P1.05 needs the socket's 5 V or the port never attaches** to a computer. It powers nothing.
- **Three 5 V that never meet:** the socket's VBUS, the bank's 5 V output, and the board's own USB-C 5 V
  (P1.07). Any two joined is two supplies fighting; the bank's 5 V on P1.07 would charge the cell from itself.
- **Never 5 V on P1.09 or P1.11.** They go straight to the processor. The first board of this project died
  while a cable's red wire was being moved near them.
- The header port is wired by hand, so it runs at full speed (12 Mbit/s) only.

## 8. The case

<img src="../media/models/family.png" width="480" alt="The case's printed parts drawn side by side: the shell, a flat cover and two backs">

The printed parts are in [mech/](../mech/) as 3MF. They are the files as they came off the printer queue, with
their working names; nothing there is a finished, documented assembly yet. [The case](case.md) shows what each
file is, drawn in 3D, so you can find the ones you want before you open a slicer.

<img src="../media/back-and-case.jpg" width="360" alt="The panel's back with its wiring, and below it the empty case lying over the clutter of the bench">

*The panel's back beside the open case.*

Four more from the bench, in order. They are larger, with what is in each, in
[the real one](photos.md#inside-and-the-build).

| | | | |
|:-:|:-:|:-:|:-:|
| <img src="../media/photos/build-back.jpg" width="200" alt="The back of the panel covered in thin hand-soldered wires, two green adapter boards joined by a rainbow ribbon in the middle and no computer on them"> | <img src="../media/photos/build-computer.jpg" width="200" alt="The same back with a small black computer board with a heat sink plugged in at the middle"> | <img src="../media/photos/build-controls.jpg" width="200" alt="The shell from inside: a green potentiometer at the top edge, a small button on a twisted lead, a small black board where thin wires meet, and a pink flat cable"> | <img src="../media/photos/inside-open.jpg" width="200" alt="The finished device face down with its back off: the computer board, two blue relays, a battery under black tape, and the panel's light showing round the boards"> |
| 12-25: the back wired, the computer's socket empty | 12-26: the computer on | 12-26: inside the shell | 12-29: finished, the back off |

## 9. Before you power it

1. Meter from cell + to ground with everything connected: not a short.
2. Board out, cutoff switch off: 3.3 V pins and signal pins read no voltage.
3. Panel alone on a bench supply at 4.2 V, limited to 0.3 A, CTRL low: nothing lights, nothing gets warm.
4. Then the board, with the panel's supply switch off, and let the software switch the panel on.

Then: [the software](build-software.md).
