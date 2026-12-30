# Guyght Phone: Hubba on the PocketBeagle 2

**The device is the Guyght Phone and its desktop is guyghtOS** (Kevin, 2026-12-18; the desktop was called
JumperlOS until then). Hubba is still the name of the panel's driver: the program, its service and its files.
[START-HERE.md](START-HERE.md) is the guide for whoever holds it; [TOOLS.md](TOOLS.md) for whoever writes for it.

The Hubba panel driver ([../README.md](../README.md)) on a PocketBeagle 2, with a magnet fit
from Testolomew running beside it. `../src/main.cpp` and its headers are compiled exactly as
they are for the RP2350; everything in this folder is the board under them. The RP2350 build
is untouched but for one number a build may now name: the data rate's top (`HUBBA_TOP_KBPS`
in `../src/menu.h`, 25,000 there as before, 28,000 here).

**It drives the panel** (first on 2026-12-11, at 19.2 Mbit/s and GCLK 25 MHz, brightness
4096): colour bars, the white chip test and the show patterns come out right, seen through
the desk camera. No encoder, pot or magnetometer board has been wired yet. What has and has
not been checked is listed under [What is checked](#what-is-checked).

**At 25 Mbit/s the panel shows 100 frames a second** (life, 2026-12-11): a frame loads in
9.1 ms and the next follows 10.0 ms after the last. At the default 20,000 kbit/s, which
runs as 19.2 Mbit/s, it is 79 (11.6 ms and 12.6 ms). A frame is 207,360 symbols: 8.3 of
those 10.0 ms at 25 Mbit/s. The other 1.7 ms does not shrink with the data rate (0.8 of the
load that is not data, most likely the swap waiting for the scan; the encode, 0.4; drawing
the picture and handing it over, 0.5), which is why 30 % more data rate gave 26 % more frames.

**This build's menu goes to 28,000 kbit/s,** which runs as 27.8 Mbit/s, the fastest PRU0 does
(9 cycles a symbol): 108.7 frames a second with life, a frame loading in 8.35 ms. The RP2350
build keeps its 25,000 (`HUBBA_TOP_KBPS` in `../src/menu.h`; this folder's Makefile names
28,000).

**A picture is on the panel 8.9 s after the board is reset** (it was 23.0 s): see
[Starting with the board](#starting-with-the-board).

**CTRL has to be low.** With the panel's CTRL line high, blue all but goes out (white turns
yellow, cyan green, magenta red); left floating, as `main.cpp` leaves it, it drifts on this
board and the picture comes and goes, or changes when a finger touches the pin. So this
build drives CTRL low from the start (`--ctrl` changes that).

Measured on the board before the panel was wired, at the menu's top rates (data 25 Mbit/s,
GCLK 25 MHz):

| | PocketBeagle 2 (measured, no panel) | RP2350 (../HANDOFF.md) |
|---|---|---|
| Encoding a frame | 0.4 to 0.6 ms | part of the 25 ms below |
| Loading it and swapping | 9.6 to 10.1 ms | about 25 ms with the encode |
| Frame to frame, life at speed 1000 | 10 to 13 ms | 25 to 36 ms |
| One magnet fit (made-up readings), beside those frames | 0.15 to 0.35 ms as a rule, 5.4 ms at most | 17 to 30 ms on Testolomew's CH32H417 |
| USB video, every row of every frame | 92.6 frames a second | 16 |

## Wiring

**Drawings: [wiring.html](wiring.html)** (open it in a browser): the panel's tails to the
header pins, the same wires as they land on an FPC-40 breakout plugged onto P2, then the
controls, pot and magnetometer, on the board as seen from above.
`make wiring.html` draws it again from the pin table in `board/link.h`.

All signals are 3.3 V, as on the RP2350, so the same series resistors and the same panel
supply. **This is not the pin table of the first plan:** five of that table's pins turned
out to be analog inputs. It was changed again, twice, on 2026-12-11, for a ribbon soldered
to a breakout that plugs onto P2: every panel wire is on P2 now, in the order of P2's pins
as far as the PRUs allow (DATA5 and DCLK land a few places out of the ribbon's order, and
LAT and GCLK swap at the end).

| FPC pin | Signal | Header pin | Driven by | `main.cpp` calls it |
|---|---|---|---|---|
| 1 | DATA1 | P2.02 | PRU0 | GP0 |
| 3 | DATA2 | P2.04 | PRU0 | GP1 |
| 5 | DATA3 | P2.06 | PRU0 | GP2 |
| 7 | DATA4 | P2.08 | PRU0 | GP3 |
| 9 | DATA5 | P2.20 | PRU0 | GP4 |
| 23 | LAT | P2.35 | PRU0 | GP5 |
| 21 | DCLK | P2.24 | PRU0 | GP6 |
| 25 | GCLK | P2.34 | PRU1 | GP7 |
| 11 | A | P2.17 | PRU1 | GP8 |
| 13 | B | P2.18 | PRU1 | GP9 |
| 15 | C | P2.22 | PRU1 | GP10 |
| 17 | D | P2.28 | PRU1 | GP11 |
| 19 | E | P2.32 | PRU1 | GP12 |
| 26 | CTRL | P2.36 | a plain GPIO | GP13 |
| 10, 22 | GND | P2.15, P2.21 | | |

| What | Header pin | `main.cpp` calls it |
|---|---|---|
| The drum (three legs with no common one), A and B | P1.34, P1.35 | GP14, GP15 |
| The drum's middle leg, C: held low while Hubba runs (`hw::DRUM_C`; on a ground pin until 2026-12-24, which works too) | P1.29 | none: `main.cpp` does not know it |
| OK | P2.10 | GP16 |
| Back: no pin since 2026-12-26 (a button never fitted; it had P2.19, now the soft clicker's) | | GP17 |
| Next, and beside it the drum's own push (its switch is not to be relied on: kept off OK, 2026-12-18) | P1.08 | GP18 |
| The knob's wiper (its ends on 3V3 and GND) | P1.19 | GP26 |
| The cell tap (first the meter's probe B) | P1.21 | GP27 |
| The panel's supply switch | P2.33 | |
| The clicker | P2.30 | |
| The soft clicker, a second relay (since 2026-12-26; until then Back's pin, a button never fitted) | P2.19 | |

The rest of the two headers is in two more tables: [toy_pins.h](toy_pins.h) (A, B, the trackball, the motion sensor,
on P2) and [tmag_pins.h](tmag_pins.h) (the sixteen Hall sensors, on P1; P1.30 and P1.32, once the serial magnetometer
board's, are two of them). [wiring.html](wiring.html)'s third drawing has every pin of both headers, drawn from the
three tables, and the header's own supply, ground and USB pins from sheet 16 of the board's schematic.

- Each control is a switch to ground, as on the RP2350; the pins' own pull-ups are on.
- The second encoder (GP19 to GP21) has no pins here. It reads as never touched.
- The menu and the `controls` command still say "GP14" and so on: those are `main.cpp`'s
  names. The tables above are the translation.
- P2.33, P2.30 and P1.29 were left alone at first. Until 2026-12-13 the board's boot entry gave them to the
  TechLab cape (two buttons and a buzzer to the kernel); since then it loads no TechLab overlay
  (`/boot/firmware/extlinux/extlinux.conf`: the label `hubba`; the file of before is beside it as
  `extlinux.conf.before-techlab-out`), and the three were plain free pins. P1.29 was until 2026-12-24: the drum's middle leg is on it, held low
  (`hw::DRUM_C` in [board/link.h](board/link.h)). Since 2026-12-25 the drum's middle leg is on P1.08 (`DRUM_C`), the ball's press on P2.19, A on P2.01, B on P2.27 and the drum's own press on P2.29 ([toy_pins.h](toy_pins.h)); Back and Next, which are not fitted, have P2.31 and P1.29.
- **P2.33 is the panel's supply switch** since 2026-12-15 (`hw::POWER` in [board/link.h](board/link.h);
  [power-wiring.html](../archive/power-wiring.html) has the circuit, a 3 V relay in the panel's + lead with its coil on the cells): high
  while Hubba runs, an input held low at any other time. **P2.30 is set aside for the clicker**, a second 3 V relay
  pulsed for a click you can feel (the same page, drawing 5). [click.h](click.h) plays it: a pattern each for a
  button going down (`press`, and `ab` for A and B), a step of the drum (`step`), the wand's tap (`tap`, which
  `deskd.py` asks for) and whatever an app asks (`ask`). A line in the `say` file plays or sets one: `click tap`,
  `click tap=10 40 10` (in, out, in, milliseconds), `click 15 30 15`, `click list` (into the file `click`). Written
  on 2026-12-16 and checked on the Mac only: it has never moved a relay, and its patterns are guesses. **P1.21 is also the cell's tap** (the battery on the desktop's line, `desk/battery.py`). Both are
  on the board since the build of 2026-12-18; the clicker's pin has not moved a relay yet.
- **P2.19 is a second, softer clicker** (2026-12-26; Kevin: "i'm going to use the other unused relay as a secondary,
  softer click"): `hw::CLICKS[1]` in [board/link.h](board/link.h), wired as the first (the pin, IN, through R3 680 Ω to a
  transistor's base, R4 10 k from IN to ground, the coil from the cells' + to the collector with a diode across it:
  [power-guide.html](power-guide.html), section 4), with more ohms in the coil's lead for the softness. **Never a
  coil on a pin itself:** 25 Ω on 3 V is 120 mA, and on 2026-12-16 the first clicker's coil on P2.30 held that pin
  low. Back (`main.cpp`'s GP17) has no pin now and reads as never pressed.
- **Which relay plays each kind of click is his to pick** (Kevin: "keep current relay on the probe taps and make a menu
  item to pick for each thing, we can also do doubles where both fire on button presses"; then "add separate options for
  A, B, drum click, ball movement, ball click"): **Settings → Clicks** (a category of its first page since 2026-12-28; until then under Controls) has a row a kind, each Main, Soft,
  Softer, Both or Off, and three last rows, **Soft ms**, **Softer ms** and **Fast roll +**:

  | Row | setting | the click ([click.h](click.h)) | as it comes |
  |---|---|---|---|
  | A | `click_a` | `a`: the A button goes down | Both |
  | B | `click_b` | `b`: the B button goes down | Both |
  | Drum turn | `click_step` | `step`: a detent of the drum | Main |
  | Drum click | `click_drum` | `drum`: the drum's own press | Both |
  | Ball roll | `click_roll` | `roll`: the ball rolling, a click every 40 ms at the most ([toy.h](toy.h): `ROLL_GAP_MS`) | Off (it never clicked) |
  | Ball click | `click_ball` | `ball`: the ball's press | Both |
  | Probe tap | `click_tap` | `tap`: the wand touches the glass | Main |
  | Apps | `click_ask` | `ask`: whatever an app asks for | Main |
  | Soft ms | `click_long` | how long every pulse of a kind on Soft is: 1 to 60 ms (its own length since 2026-12-27; Kevin, having heard the two: "widen the spread a bit between the 2 strengths") | 12 ms (his, that day: 6) |
  | Softer ms | `click_short` | how long every pulse of a kind on Softer is: 1 to 60 ms | 3 ms (his choice of 2026-12-27; it came as 4) |
  | Fast roll + | `click_fast` | how much longer the Ball roll's click is at the fastest roll than at a slow one: 0 (off) to 30 ms | +6 ms (not heard yet) |

  **The lengths' range is 1 to 60 ms for both** (Kevin, 2026-12-27, with Soft at the 6 its row then began at: "for
  soft and softer clicks, let's allow a larger range for timing"): every millisecond to 20, then 24, 30, 40, 50 and
  60, which is the longest [click.h](click.h) holds the coil in (`MOST_MS`). Until that day Softer was 1 to 10 and a
  cap (a pulse was cut to it at the most, so more than the pattern's own length did nothing) and Soft 6 to 30.

  **The ball's roll clicks longer the faster it rolls** (the same day: "make some speed dependency, so a softer ball
  roll gets longer the faster its moving"). [toy.h](toy.h) counts the ball's steps since its last click: one is a slow
  roll, whose click is the row's own length; seven or more (`ROLL_FULL`; `HUBBA_ROLL_FULL` on the board) is the
  fastest, whose click is "Fast roll +" longer; between, in proportion (`roll_more`). Whatever relay the roll is on.
  And the gap between a roll's clicks is twice the click's length at the least (40 ms otherwise), so a long click
  still lets the coil go. Only the roll: the drum's step and the presses are as they were. **Never heard: where
  "fastest" is and how much more are guesses from his recorded steps.**

  **Softer** (2026-12-26; Kevin: "let's make an even softer click for the ball by pulsing for a shorter duration and
  make it selectable in the menu") is the soft relay in for "Softer ms" every pulse: a relay let go before its
  armature lands ticks more quietly, or not at all (his ear says which; it will change with the cells' voltage). Every row has the word, the ball's two being what it was asked
  for. A step of "Softer ms" plays 14 ms on Softer, so the length is heard as it is chosen. In [click.h](click.h):
  `relays roll=softer`, `click short 3`, `click long 12` and `click fast 6` (which play nothing), `short_ms`,
  `long_ms`, `fast_ms`. Main and Both play each click's pattern as it is written.

  (`press`, OK and Next, has no row: neither is fitted; `ab`, two pulses, is an app's to ask for.) `desk/probe.py`
  has the table (`CLICK_RELAYS`); [click.h](click.h) starts with the same. `deskd.py` says them to Hubba at its
  start, when one is changed (and then plays that kind, so the choice is felt) and once a minute, in as many lines
  as the `say` file's 80 letters want: `click short 4`, `click relays a=both b=both step=main drum=both roll=off ball=both tap=main`,
  `click relays ask=main`. `click soft 12 30 12` (or `both`, `main`, `softer`) plays numbers on that relay; `click list`
  ends with `short 4` and the relays. **See HANDOFF.md for what is built on the board and what has been felt.**
- Never more than 3.3 V on P1.19 or P1.21.
- The table lives in [board/link.h](board/link.h) (`PINS`). A pin moved there is moved
  everywhere, and the build refuses a table the firmware cannot serve.
- **How free the table is.** DATA1 to 5 and DCLK are fixed: PRU0 writes them as one byte,
  which is these six pins on P2 (and P1.20). LAT is written a cycle later into the next
  byte, which puts it on P2.35 (or, with another shift, P2.17, 18 or 22). GCLK and A to E
  can be on any of PRU1's pins in any order. CTRL and the controls can be any plain GPIO.
- **P2.35 and P2.36 are also analog inputs** (ADC inputs 5 and 7), which is why they were
  passed over at first. Driving them is fine. P2.35 has some 40 kΩ to ground through its
  ADC input, so LAT rests low when nothing drives it; P2.36 floats, as CTRL is meant to.
- **Not done, and possible:** the panel's wires in the ribbon's exact order. PRU0 would
  have to write wider symbols: a rework, and half the sender's slack.

## Build and run

The Mac has no compiler for the board, so the program and the PRU firmware are built on the
board itself (it has g++, make and TI's `clpru`).

On the Mac, in this folder:

```
make check                     the program against a model of the PRUs; the fit against a made-up magnet
make push BEAGLE=user@host     copy ../src, ../tools, this folder and Testolomew's fit files to the board
./hubba                        the same program on the model: it prints a port for the menu and the tools
```

On the board, in `~/Hubba/Beagle`:

```
make                           the program and both firmwares (a minute or so)
sudo make install              the firmwares into /lib/firmware
sudo make check-pins           what the firmwares put on the pins. Nothing may be wired to them
sudo ./hubba                   run it. Ctrl-C stops it
cat /tmp/hubba-status          what it is doing, rewritten every second
```

- **The serial port.** `./hubba` takes the USB serial port (`/dev/ttyGS0`, which the Mac
  sees as `/dev/cu.usbmodem…`) if nothing else holds it. As the board comes, a login prompt
  does, so it says so and uses a pseudo-terminal, whose name it prints. To free the port:
  `sudo systemctl stop serial-getty@ttyGS0` (`make service` masks that prompt for good).
  Started before the port exists, as the service starts it, Hubba begins on a
  pseudo-terminal and moves to the port two seconds after it appears. With the port free, `tools/knob.py`, `tools/grab.py`,
  `tools/send_video.py` and a serial monitor work from the Mac as they do with the RP2350,
  and find the port by themselves.
- **Stopping.** Ctrl-C, SIGTERM, or its terminal or ssh session going away: both PRUs are
  stopped and every pin put back to rest (an input, nothing driven: what the board's pads
  are after it starts). `kill -9` does neither: run `sudo ./hubba --seconds 1` afterwards
  to tidy up.
- **Settings** (the RP2350's flash) are files in `./data`, or the folder given with `--data`.
- **Root** is needed for `/dev/mem` and for starting the PRUs.
- **At every start of the board:** `sudo make service` installs a systemd service
  (`hubba.service`) that runs it among the first things at boot, and masks the login prompt
  on the USB serial port; `sudo make no-service` undoes both. It is installed on the board
  now. Stop and start it with `sudo systemctl stop hubba` and `start`, and read its output
  with `journalctl -u hubba`: it says how far into the board's start the picture was up, and
  logs every stop of the scan over a millisecond. More under
  [Starting with the board](#starting-with-the-board).
- `--ctrl low | high | floating` says how the panel's CTRL line starts. Low unless told.
- `./hubba --port /dev/ttyGS0 | pty`, `--data DIR`, `--fit /dev/ttyS7 | none`, `--seconds N`.
- `make push` uses rsync without file times on purpose: the board's clock is not the Mac's,
  and `make` goes by the times.

## Starting with the board

From the board's reset to a picture on the panel, timed on film from the desk camera
(2026-12-11, each a restart by `systemctl reboot --force --force`, so a warm reset: a cold
power-on was not timed):

| | reset to picture |
|---|---|
| As first installed: Hubba after the USB gadget script, late in the boot | 23.0 s |
| The boot menu no longer waits, and the kernel starts quietly | 16.2 s |
| Hubba started with the very first things | 8.9 s |

Where the 8.9 s go: about 4.1 s before Linux (the ROM, the two loaders, U-Boot reading and
unpacking the kernel), 1.8 s of kernel, 1.8 s of systemd getting ready to start anything,
and 1.2 s loading the PRUs' driver and Hubba from a cold card (0.25 s of that is Hubba's own
start). `journalctl -u hubba` gives the Linux part of every start: "The picture is up 4.80 s
into the board's start." Two more starts, at 18:22 and 18:25 with the desktop installed, said
4.69 s and 4.79 s (ordinary reboots, so the film cannot give the reset: at 18:22 the picture
was back between 9 and 10 s after it by the shutdown's own times).

What was changed on the board for it:

- **`/boot/firmware/extlinux/extlinux.conf`:** `prompt 0` under the title, `timeout 10` for
  `timeout 50`, and `quiet` at the end of the default entry's `append` line. The title line
  switches U-Boot's prompt on, and the menu then waited five seconds for a key on the serial
  console at every start. The file as it was is beside it: `extlinux.conf.before-hubba`.
  Do not write `timeout 0`: with the prompt on that may wait for ever (not tried).
- **`hubba.service`** has `DefaultDependencies=no` and nothing to wait for, loads the PRUs'
  driver itself (the kernel would get to it at ten seconds), and hangs on `sysinit.target`.
- **The login prompt on the USB serial port is masked** (`serial-getty@ttyGS0`): the gadget
  script asks for it some seconds after Hubba has started.

What Hubba does to start that early: it finds the PRUs by name (they are `remoteproc0` and
`1` now, not `2` and `3`: the numbers are only the order the drivers came in), waits up to
ten seconds for them, begins on a pseudo-terminal and moves to the USB port when the gadget
script has made it, holds a file write until the disk stops being read-only (the count of
starts, for the boot cycle: in the timed start the disk became writable at 4.92 s, after
the picture, and the count was written), and keeps asking for the ADC until its driver is in.

What it costs:

- **The rest of the board is ready later.** Hubba's two spinning threads have two of the
  four cores while everything else starts: ssh answered 20 s into Linux where it was 11 s,
  and the Mac's tools reach Hubba at about the same time (the USB port comes at 19 s).
- **The picture blinks while the board finishes starting.** Hubba's log of the 18:22 start
  has the scan standing still for 5 to 48 ms in nearly every two seconds from 7 s to 39 s
  into the start (22 stops in the first minute, with the desktop starting too), and the film
  shows the dark frames. In the first timed early start, without the desktop, the film has
  eight such frames in twelve seconds and none after. These are the stops of the scan
  described under [What differs](#what-differs-from-the-rp2350-build), each when a program
  starts on one of Hubba's two cores. Not tried: keeping everything
  else on cores 0 and 2 (`CPUAffinity=0 2` in systemd's `system.conf`, `0-3` for Hubba).

**If the board ever fails to come up:** put its card in a computer and, in
`extlinux/extlinux.conf` on the first partition, add `systemd.mask=hubba.service` to the
last `append` line; or copy `extlinux.conf.before-hubba` over the file to undo the menu
change as well.

What would take more off, none of it done: starting Hubba from a small program run before
systemd (the 1.8 s systemd spends getting ready), and a shorter road through the loaders
(the 4.1 s before Linux, which cannot be seen without the serial console).

## The desktop

**The board also runs a small X desktop on the panel, guyghtOS** (2026-12-11; JumperlOS until 2026-12-18): a 135 × 160
screen, the panel on its side, in a Mac OS 9 or a Light Phone look, with the magnet probe
and an on-screen keyboard, the Mac's or a USB mouse and keyboard, and Hubba's patterns,
Testolomew, a terminal and diagnostics as apps. It comes up by itself some twenty seconds
after Hubba has the panel, which shows the Jumperless mark's zoom over the start's log meanwhile.
All of it is in [desk/README.md](desk/README.md); [JUMPERLOS-PLAN.md](../archive/JUMPERLOS-PLAN.md) is
the plan and state of the night it grew in, under its name of then. What touches this folder:

- **The picture is upright: 135 × 160** (`HUBBA_UPRIGHT`, which the Makefile sets; `make
  UPRIGHT=` builds for a panel lying down). The patterns, the automata and the on-panel menu
  draw it that way, and one function of `../src/pixels.h`, `at()`, turns it onto the chips.
  `--top left|right` says which edge of the panel is its top (left). Video frames, the stored
  picture and the picture `grab.py` reads stay 160 × 135 on the wire, as the panel has them,
  so those show on their side.
- **Hubba shows the X screen in place of a pattern while the file `/run/hubba/desk` exists**
  ([desk.h](desk.h), included by `hubba.cpp`). Remove the file, or pick a pattern, and the
  panel is Hubba's again. The screen is dimmed to what level 4096 at low gain would give,
  by scaling the picture: the saved level and gain are never changed.
- `../src/main.cpp` has two hooks for it, which only this build defines: one in
  `host_command` (`HUBBA_HOST_HOOK`: the lines `hid ...`, `desk on` and `desk off` from the
  computer) and one in `setup()` (`HUBBA_START_HOOK`: Hubba starts in the start-up pictures
  or the desktop, not in a pattern). The keys that stand in for the on-panel menu's knob and
  buttons are one function there now (`control_key`), which the desktop calls too.
- **The start-up pictures** ([desk.h](desk.h), from `desk/boot.bin`): in the board's first
  minute Hubba shows the zoom and the loading picture until the desktop is there, under the
  desktop's brightness budget. No `boot.bin`, or no desktop within a minute: the patterns.
- **The magnet's place goes to the desktop**: fifty times a second while a sensor answers,
  Hubba writes the fit to `/run/hubba/input` as `f X Y Z OK ERROR`, and `desk/probe.py` makes a
  mouse of it.
- `python3 ../tools/desk.py` on the Mac shows the panel's picture in the browser and sends
  the mouse and keys. `knob.py`, `grab.py` and `send_video.py` work as before.
- `sudo make desk-service` and `no-desk-service` switch the desktop's own unit
  (`guyghtos.service`) on and off; `hubba.service` knows nothing of it.
- `make check` runs `check_desk` as well.
- [testolomew/](testolomew/) is Testolomew's whole UI built for Linux, as one of the apps.

## How it is built

| On the RP2350 | Here |
|---|---|
| PIO program `mbi_data` | PRU0, [pru/data.asm](pru/data.asm) |
| PIO program `mbi_scan` | PRU1, [pru/scan.asm](pru/scan.asm) |
| DMA into the PIO's FIFO | whoever sends copies the bytes into a 16 KB ring in the PRUs' shared RAM; PRU0 empties it |
| The PIO's "stalled" bit | "PRU0 has reached the end of the ring" |
| The PIO interrupt after each pass | a thread on a core of its own that watches for PRU1 parked and calls `pass_isr` |
| The second core | a thread, at real-time priority (it is the one that loads frames) |
| The 1 kHz timer for the controls | a thread, ahead of that one |
| Flash and EEPROM | files |
| USB serial | `/dev/ttyGS0`, or a pseudo-terminal |
| The ADC | the board's own (a small microcontroller that answers as an AD7291) through the kernel, read by a thread |

| File | What |
|---|---|
| [pru/layout.h](pru/layout.h) | where things are in the shared RAM: read by the program, the model and both firmwares |
| [board/link.h](board/link.h) | the PRUs, the pads and the GPIO registers through `/dev/mem`; the pin table; the model of the PRUs |
| [board/Arduino.h](board/Arduino.h) | the names `main.cpp` uses, on top of that |
| [hubba.cpp](hubba.cpp) | `main()`: the threads, the port, the status file |
| [fit.cpp](fit.cpp) | the fit thread |
| `check_model.cpp`, `check_fit.cpp`, `check_pins.cpp` | the three checks |
| [wiring.py](wiring.py) | draws [wiring.html](wiring.html) from the pin table |
| [probe/](probe/) | the small PRU programs the board's numbers were measured with; `rate.py` (the frame rate of the running Hubba) and `say.py` (hand it a `knob.py` line from the board while a serial monitor on the computer holds the port) |

The four cores, one for each thread that is busy: 0 the main loop (with the controls'
timer and the ADC thread), 1 the frame thread, 2 the fit, 3 the pass thread.

**Since 2026-12-22 the frame thread and the pass thread sleep where they used to look all the
time, AND THAT HAS NOT RUN ON A BOARD YET (there was none):** the frame thread while PRU0's
ring is full (`RING_NAP` in [board/link.h](board/link.h): a quarter of the time the ring
lasts; it had its whole core for the 12.4 ms a frame is on its way), the pass thread from a
park until `PASS_EARLY_US` before the next is due ([board/Arduino.h](board/Arduino.h): 200 µs;
it had core 3 whole, always). Either constant at 0 is the old way. What to read on the first
run, in `/tmp/hubba-status`: `park ... the longest` (as under "A park lasts" below, or the
pass thread wakes too late), `sleep` (the pass thread's share asleep, and how often the scan
stood parked as it woke: that should stay at nothing), `ran dry` and `load and swap` (12.4 ms).

## What differs from the RP2350 build

- **Rates are whole PRU cycles.** A PRU cycle is 4 ns, and a symbol or a GCLK period is a
  whole number of them, never faster than asked. 25 Mbit/s is exactly 10 cycles. 20 Mbit/s
  would be 12.5, so it runs at 13: 19.23 Mbit/s. GCLK 25 MHz is exactly 10. The menu shows
  what was asked; `/tmp/hubba-status` shows what is made.
- **The data rate's top is 28,000 kbit/s here,** 25,000 on the RP2350 (`HUBBA_TOP_KBPS`:
  `../src/menu.h` has the RP2350's, where 25,000 is the last whole division of its clock,
  and this folder's Makefile names 28,000). PRU0's fastest loop is 9 cycles, 27.8 Mbit/s,
  and that is what 28,000 runs as. (It was 8, until LAT's own write took a cycle.) GCLK's
  top is 25,000 kHz on both.
- **"CPU 250 MHz"** on the menu's status line is the PRUs' clock.
- **DCLK between symbols.** Every 2048 bytes PRU0 reports its place, which adds about 21
  cycles (84 ns) between two symbols. If the ring runs empty in mid-frame, DCLK stands
  still until more arrives; the status file counts that. It read 0 through every run of
  the patterns, and 3 after ten minutes that included the USB video (when, and what held
  the sender up, was not caught).
- **Rising edges only:** DCLK rests high between symbols and falls as the next data is
  written. The PIO lets it fall half a symbol after the rise.
- **A park lasts as long as Linux takes to notice it.** 0.6 to 0.8 µs as a rule; 20 to 70 µs
  a few times a second, when the kernel's own tick holds the pass thread up; 0.1 to 0.2 ms
  was seen while other programs were being started on the board. The scan stands still for
  that long (a pass is 0.6 ms).
- **The controls are looked at 1000 times a second** by a thread; it was 0.2 ms late at the
  most with frames loading flat out.
- **`Serial` is always "open".** Whether the Mac has the port open cannot be told from the
  board, so the menu page is drawn once at the start, not at each opening. The tools throw
  away what is waiting when they open the port, as they already did.
- **`park`** never returns, as on the RP2350, where reset ends it. Here Ctrl-C does.
- **CTRL starts low,** not floating: see the top of this file. The menu shows it as low
  and can still change it (at the menu, with Enter; the tools cannot set it).
- **When Hubba is not running,** the fourteen panel pins are inputs with the pads' weak
  pull-downs, so a powered panel has no input floating. From the board's power-up until
  Hubba first starts they do float: a resistor from CTRL to ground on the panel side would
  cover that.
- **The scan stops for as long as the pass thread is kept off its core.** With nothing else
  going on that is under 0.1 ms. While other programs were being started on the board (ssh
  commands, a service restart) single stops of 3 to 43 ms were recorded, and the ring ran
  dry then too (42 times in a quarter of an hour of ssh commands; that makes a frame late
  and loses nothing). In the quiet minutes between: no dry ring, no stop over 0.3 ms.
  Hubba now starts while the rest of the board is still starting, so these stops show as
  blinks in the picture's first seconds: see [Starting with the board](#starting-with-the-board).
- **The pot.** A reading is up to 3 ms old. The test for "is a pot there" uses the pads'
  own pulls, which swing an open pin from rail to rail (measured).

## The sixteen TMAG sensors

**Sixteen TMAG5273 Hall sensors sit on the back of the panel** (four on each of four boards,
2026-12-11), wired to header P1 through a second FPC-40 breakout: one clock shared by all,
a data line each. **Wiring: [tmag-wiring.html](tmag-wiring.html)** (`make tmag-wiring.html`
draws it from [tmag_pins.h](tmag_pins.h), which has every pin and every sensor's place).
**As of that evening the code runs against sensors made of software only: no real sensor
had been wired.**

**The breakout, 2026-12-12:** a second FPC-40 board on P1, like the panel's on P2. Its two
sides are printed differently, and the side Kevin solders on (marked "FPC-40P 1.0MM", read off
the desk camera) has P1's numbers with each pair swapped over: the hole printed 1 is on P1.02,
the hole printed 2 on P1.01. Section 3 of the page draws that side with the numbers printed
there (`PRINTED` in `tmag_wiring.py`), and has the meter check that says whether the board
is on P1 the way drawn: the holes printed 15, 16 and 21 are ground, 22 is not, 13 is 3V3.
**Those are the underside's numbers, and only that page uses them now.** With the PocketBeagle
out, the side that shows is the 0.5MM one (the white socket), which prints 41 minus them beside
the same holes. Since 2026-12-25 every other page names P1's holes by the side that shows, as
"hole n" (`pad()` in `controls_wiring.py`: P1.01 is hole 39, P1.02 hole 40, P1.36 hole 6).
The wires are on that side's 1.0 mm strip of pads (pad k is the hole printed k), and the
board goes under the PocketBeagle with **that side away from it** (the 0.5MM side, with the
white connector, against the PocketBeagle). **Confirmed on 2026-12-12 by the sensors
themselves**: plugged on that way, eight of sixteen answered at their own pins. The other
way round (1.0MM side against the PocketBeagle) every pad is on another pin and the supply
wire is on P1.24's 5 V: it was plugged on so first, for a few minutes.
(He first meant to use a Jumperless "SBC/SMD/OLED" adapter board. It joins seven of its
header's holes as ground and two as 5 V, so it cannot go on P1 as it comes; HANDOFF.md,
2026-12-12, has what was worked out before he dropped it.)

- **How they are read** ([tmag.h](tmag.h)): I2C made by hand on seventeen GPIO lines at
  50 kHz (`HUBBA_TMAG_KHZ` names another rate). Each sensor is alone on its data line, so
  each answers at its factory address, B parts and A parts alike, none needs a new address
  at power-up, and one transaction of 72 clock pulses reads all sixteen. The settings are
  Testolomew's (`TMAG5273.cpp`): X, Y and Z continuously, low noise, 32 samples a result.
- **Hubba looks for them by itself**: its fit thread reads them a hundred times a second,
  looks ten times a second for any that does not answer yet (once a second when all sixteen
  do), and drops one that goes quiet or loses its power (it is found again).
  **`/run/hubba/tmag` is the table of them**, rewritten ten times a second, a row a sensor
  with the pad its wire is on. One that answers: address, field, readings and misses a
  second, how often it has been found (a joint that comes and goes counts up). One that does
  not: why, as far as the lines can tell. Before each search every line is tried on its own
  (`Array::look()`): held low by something, going low with the clock (joined to SCL), staying
  high when held low (on a supply), or joined to another sensor's line; none of those is
  searched, and a line on the clock must not be (holding it low spoils the clock for all the
  others). A line that is free says how far its sensor got: silent at the four factory addresses and
  then at all 127 (the others are swept, eight a search; a TMAG5273 found at one of them is
  set up there, another part is named and not written to), acknowledging but not the
  bytes after, acknowledging with the wrong name (the bytes are shown), or found but not
  taking its settings. Under the table: the last twelve changes with their age.
  `watch -n 0.2 cat /run/hubba/tmag` while wiring. **As a picture**: `python3 tmag_issues.py
  --watch GuyghtPhone@ADDRESS` on the Mac keeps `tmag-issues.html` live: the photo of the panel's
  back, turned the way it lies on the bench (`TURNS` in the script), every sensor ringed
  green (answers), amber (silent) or red (its data line is wrong) with its pad, and the strip
  of pads coloured the same. At boot a kernel LED driver takes
  P1.33's other ball back after Hubba starts: `Board::rest()` puts it to rest again.
- **They are the fit's readings now** (`--fit tmag`, the default on the board; `--fit
  /dev/ttyS7` is the serial magnetometer board as before, `none` neither). The fit's answer
  is in millimetres from the middle of the panel seen from the front, z out of the display.
- **The pins** (all tried on the board with nothing wired, `probe/pins_p1.py`): the clock on
  P1.02, the data lines on P1.04, 06, 10, 12, 13, 20, 23, 25, 26, 27, 28, 30, 31, 32, 33 and
  36, on the pads' own pull-ups; 3V3 from P1.14, ground on P1.16. That is every free GPIO of
  P1 but the three the controls are to have (P1.08, P1.34, P1.35). It takes over, while
  Hubba runs: the UART's pins (P1.30, P1.32: so the serial magnetometer board cannot be on
  them at the same time), I2C bus 2's (P1.26, P1.28), two TechLab PWM pins (P1.33, P1.36)
  and, as digital lines, ADC inputs 2, 3, 4 and 6 (P1.23, P1.25, P1.27, P1.02).
- **Where they are** was measured on 2026-12-12 from a desk camera picture of the back as
  it now is: the lens's bulge taken out, squared to the white rim's outer corners, each part
  brought down from the height its board stands at by the board's own 2.54 mm holes. Good to
  about 0.3 mm on a board and 0.5 mm from board to board; the picture and the scripts are in
  `probe/places-2026-12-12/`. The first table (from a picture of the boards lying loose)
  had the two rows 89.1 mm apart where they are now 96.7, and each row's uneven spacing
  running the wrong way for the lines that read it. **The table is the back's mirror
  image** (`tmag_pins.h` says how to hold the panel to read it), and as soldered the lines
  are not on the parts the wiring guide's picture rings: either its two rows are the other
  way round (sensors 1 to 8 the parts it rings 9 to 16), which is how the table is written,
  or each row is numbered from its other end. The fit cannot tell those two apart (they
  are one table to 0.4 mm after a 3.3 mm shift that a calibration takes up); which edge of
  the picture the USB socket is behind does. No wire has been traced.
- **As soldered, and which way the parts are turned: found with a real magnet on
  2026-12-12** (`tmag_pins.h` and `tmag.h`'s `to_array` have both, with how). Three of the
  wires are on one place round from the drawing: S10 is on P1.28, S11 on P1.30, S12 on P1.27
  (the table and the wiring page now say so; nothing needs resoldering). The parts are turned
  270 (upper boards) and 90 (lower), as the paint dots were first read, **but their y runs
  the other way from Testolomew's reading of the datasheet** (`to_array`: x, y, -z where
  Testolomew has x, -y, -z). Passes along one row cannot tell that sign (the wrong one only
  mirrors the magnet in the row's line, which put the pointer half a screen off for ten
  minutes that afternoon); a magnet in the middle of the panel, read by both rows, did: 1 %
  of 596 such rounds fitted one way, 76 % the other. (That sign is half of a mirror, found
  later the same day: with it the table has to be the back's mirror image, which it now is.
  Un-mirrored, the datasheet's sign fits the same to the last digit: `tmag_pins.h`.) All four boards were passed by a magnet
  and agree. With all of it a full-rate log fits to 10.6 % on the whole, 3 to 6 % at best.
  **Since** (it read: the fits put the magnet's strength at 5,000 to 9,000 by some sensors
  and at 22,000 to 24,000 by others, each steadily; two magnets, or the places?): the
  places were most of it. With them measured from the back, nine rests on the glass all
  over the panel put one magnet at 17,200 to 19,700. Two things are left: that magnet
  still reads a fifth stronger far up (22,000 from 18 mm) than on the glass (17,800), and
  the afternoon's two sessions read 13,000 at every height, so there were two magnets
  that day as well.
- **Checked** (`make check`, `check_tmag`): against sixteen made-up sensors, each an I2C
  slave on its own line: found at their own addresses, set up, read in one go, one wired
  later picked up, one gone quiet or reset dropped and found again; and the fit, on the same,
  follows a made-up magnet across the panel to 0.3 mm (the locator, on the check's own clock:
  minutes of its rules in a second). **Not checked:** anything with a real
  TMAG5273: the wiring, the pull-ups at 50 kHz on real wire, the parts' turns, the places.

## The toy's controls

A drum, five buttons, a trackball and a tilt sensor, for the desktop. **None was wired when
this was written (2026-12-13): every pin was read on the board with nothing on it, and the
code was tried against controls made of software.** Where each wire goes, and how to watch a
joint work: [controls-wiring.html](controls-wiring.html) (`make controls-wiring.html`).

- **The drum and three of the buttons are `main.cpp`'s own** (the table under Wiring: the
  encoder on P1.34 and P1.35, its push "OK" on P2.10, "Back" on P2.19, "Next" on P1.08).
  While Hubba's patterns have the panel they work its on-panel menu, as on the RP2350.
  **While the desktop has the panel they are the desktop's:** `main.cpp` has one more hook
  for the board (`HUBBA_CONTROLS_HOOK`, compiled out everywhere else), through which
  [toy.h](toy.h) takes what they did before the menu sees it: the drum is the wheel, OK is
  Return, Back is Escape, Next is F3 (a tap each: `main.cpp` says so when the button is let
  go); Back held is "home" (out of whatever shows), OK held
  the on-screen keyboard. Before this a knob click opened Hubba's menu over the desktop and
  Next changed the pattern, which ended the desktop.
- **The trackball and two more buttons** ([toy_pins.h](toy_pins.h): A on P2.29, B on P2.01;
  the ball's UP, DWN, LFT, RHT and BTN on P2.03, P2.05, P2.07, P2.25, P2.27) are plain
  lines with the pads' pull-ups, read a thousand times a second by a timer of their own
  ([toy.h](toy.h)). **Which pin has which part goes by what the pin does before Hubba
  starts**, when the board's boot entry still has it: the ball's Hall outputs and the tilt
  sensor are on pins that are inputs then; the three plain switches (BTN, A, B) and the
  ball's fourth output (RHT) are on P2.25, P2.27 and P2.29, which the kernel drives as its
  SPI bus nine seconds into every start, and P2.01, whose other ball is a PWM's output,
  each through 1 k; nothing is on P2.31, that bus's chip select, which is driven high. A line counts as changed when it has read the new level twice running.
  Each of the ball's four lines changes level once a step that way (Hall switches, not an
  encoder's pair): a step is a pixel, and one that follows the last within 80, 35 or 15 ms
  counts 2, 3 or 5. A and B are F1 and F2, down for as long as the button is and up when it
  is let go, so a game can hold them. The eight
  pins are ones of P2 nothing else used; the kernel's own account of them
  (`gpioinfo`, the pin controller's ranges) gave the lines and pads.
- **The tilt sensor** ([tilt.h](tilt.h)) is I2C done by hand on P2.09 (clock) and P2.11
  (data), by the thread that reads the TMAGs, every fourth round of theirs: 1.7 ms, 25
  times a second. (None of the board's own I2C buses reaches a free pin.) It asks which
  chip is there: an MPU-6050, 6500, 9250 or 9255, or an LSM6 (the LSM6DSV, and the older
  ones), at either of each family's addresses; with none it looks again every second. It
  gives which way is down in the picture's axes ("tilt=K" to `fit_say` is how the chip
  lies: `desk/set tilt_turn`) and counts shakes: three readings in a second more than
  0.6 g off the 1 g of a thing at rest.
- **What they become is `desk/deskd.py`'s to say**: Hubba sends it lines on the `input`
  socket (`roll U D L R`, the steps of each of the ball's four lines, `b 1 1`, `b 5 1;b 5 0`, `k F1 1;k F1 0`, `home`, `kbd`), the same
  way the computer's mouse and keys come. [desk/README.md](desk/README.md) has what each
  does.
- **Two files in `/run/hubba`:** `controls`, every control with its pins, what it reads now
  and how often it has moved (Diagnostics' Ctrl page shows it; `watch -n 0.3 cat` it while
  soldering), and `tilt`, "X Y Z N" 25 times a second while a chip answers: which way things
  fall, in g (x to the picture's right, y down it, z out of the panel), and the shakes
  counted.
- **Checked** (`make check`): `check_desk` on lines made of software (nothing wired sends
  nothing; a step, a flick, the ball's press, A and B down and up each send their line; the
  drum, OK and Back go to the desktop and Hubba's menu stays shut while the desktop shows,
  and open it as ever when it does not; the `controls` file) and `check_tmag` on a chip made
  of software (found and woken, either family; taken away and put back; which way is down
  for a chip on the back or the front; a knock is no shake, shaking is one). On the board:
  every line reads high with nothing on it, and "no chip answers".
- **Not checked: any real part.** The ball's speed and which way round it goes
  (`ball_speed`, `ball_turn`), how the tilt chip lies (`tilt_turn`) are guesses with a setting each.
  **The drum, since 2026-12-24, is read as what it is** (a Panasonic EVQVYA001: three legs, no
  common one, two of them joined at every detent; [toy.h](toy.h) `drum_joined()`,
  `ctl::Floating` in `../src/controls.h`): a click a detent. "Encoder steps" in Hubba's
  settings is no longer its. Checked on the model only until it has been turned on the device.
  (Since 2026-12-19 which of the ball's lines is which way is found out on the device:
  Settings, Controls, "Ball set-up", kept as `ball_map`. And a button whose line does what
  a line of the ball does is taken for a wiring fault, not for presses: the `controls`
  table and the Buttons page say "copies ball down".) The
  probe's magnet near the trackball will roll it (it reads its rollers with Hall switches).

## The fit

`fit.cpp` runs on its own thread and core. It reads the magnetometer board's frames from
`/dev/ttyS7` (115200 8N1), and the fit it runs is Testolomew's own code, compiled where it
lies (`TESTOLOMEW ?= ../../Testolomew` in the Makefile):

| From Testolomew `src/` | Used for |
|---|---|
| `magfit/MagFit.cpp` | `magFitSolveStep`, `magFitRefineKnownStrength` |
| `magfit/MagLocator.cpp`, `ZeroAudit.cpp`, `MagOffsetFilter.cpp` | the sixteen TMAGs' fit, whole: Testolomew's locator |
| `magarray/MagArrayConfig.h` | the locator's levels, times and weights (copied into `magarray/` less its board's table) |
| `mmclink/MmcFrame.cpp` | the frame parser |
| `magarray/MMC56x3Codes.h` | the sensors' bytes to millitesla |
| `attiny_mmc/MmcBench.h` | the frame format |

- **The sixteen TMAGs** go through Testolomew's `MagLocator` itself (2026-12-12), compiled
  where it lies: presence, the readings' smoothing, the zeros (followed, held, audited), the
  strength, the fit's acceptance, the tracker. What it asks of the rest of Testolomew's
  firmware stands in [locator/](locator): `MagArray.h` (the sixteen as the array it reads,
  and why Testolomew's own `MagArray.cpp` is not used), `Arduino.h`, `Console.h`, `config.h`.
  [fit.h](fit.h) says what each lever means to it. Hubba's own beside it: the calibration's
  strength is pinned, a fit hanging still in the air for half a minute is a zero gone wrong,
  the glass nobody has measured is learned, and the audit's gain trims are reported, not
  applied (the sensors' places are not measured well enough to tell a gain from a place).
  **One thing of the locator's is changed, at build time** (the Makefile's copy of
  `MagLocator.cpp` and `.h` into `magarray/`): it paces its cold starts, a slice every 25 ms
  and a wait of 0.4 to 2 s after two that failed, for its own board's supply. Here that
  showed a probe coming in 0.1 to 0.6 s late, so the copy has both at 0: a slice every
  round. **Measured on the two recorded sessions of 2026-12-12 with the desktop's levers of
  that evening**, against the fit that was here before: the cursor shakes 0.37 and 0.32
  pixel from round to round where it shook 2.4 and 0.68; one tracked round in a hundred is
  2.1 mm under the glass or lower where it was 8.2; it tracks 99.1 and 97.2 % of the rounds
  with a magnet plainly there where the old fit tracked 99.8 and 99.1 %. **What it loses:**
  a probe coming down fast from more than 30 mm over the glass, where the misfit is near
  the 40 % limit either way. Its fit is refused, the pointer stands where it was while the
  probe goes on, then is gone until a cold start finds it: twice in the 31 s of the second
  recording, for 0.57 and 0.46 s, the probe by then 18 and 7 mm over the glass (of the
  rounds the old fit held, the pointer was missing or over 5 pixels off in 7.6 %; in the
  first recording 1.0 %, the longest 0.15 s). A shorter coast, lighter smoothing, no axis
  prior and a misfit limit of 50 % were each tried on the recordings: none closes both,
  and the last doubles the shake. **What a round costs on the board:** 1.3 ms on average
  with the probe there, 1.8 ms when no fit holds (the old fit: 0.3 ms). **What it
  does not change:** where the magnet is put. On the nine rests of a calibration the two
  agree to 0.08 mm, heights 2 mm apart over the panel and all; that is the sensors' table
  (`tmag_pins.h`), not the fit. **And the table it was** (the places measured again from a
  picture of the back, 2026-12-12 22:00): the same nine rests with the strength left free
  read strengths 14 % apart where they were 196 %, heights within 0.34 mm rms of a plane
  where they were 2.24, and lie within 0.52 pixel of a straight map of the crosses where
  they were 2.29. On the new table, each recorded session at its own magnet's strength: the
  two lost stretches are 0.48 and 0.43 s (6.3 % of the rounds the old fit held; the first
  recording 1.0 % as before), the shake 0.31 and 0.34 pixel, the tracking as it was. (Their
  own strength, because those sessions' magnet reads 13,000 at every height and the
  calibration's 18,000: held at the calibration's 18,138 the second session is worse than
  on the old table, 9.3 % in three stretches of 0.57, 0.17 and 0.65 s. A held strength
  that is not the magnet's costs that much.)
- **The serial board's eight** go through the simple fit: each round of readings, less a
  zero, into the free fit; once a good near fit has measured the magnet's strength, each
  fit is refined with the strength held. The limits are `MagLocator.h`'s. What follows of
  `smooth=`, `floor=` and the first 50 rounds is this fit's.
- **The zero** is the mean of the first 50 rounds after the start, so start with the magnet
  away. `touch data/zero` takes a new one, and so does "fit zero" in the `say` file (the
  Settings app's "Re-zero").
- **The levers** (`fit_say` in [fit.h](fit.h); the desktop's Settings app has them on its
  Magnets page and hands them over as the file `/run/hubba/fit`): `present=` (mT as the sensors read it: no sensor
  reads this much, no magnet; once there, a magnet stays so down to half of it. For the
  TMAGs never under 0.025: their noise is 0.019 mT a reading, and the quiet recording of
  2026-12-12 has "a magnet" in a tenth of its rounds at 0.015 and in none from 0.019. The
  locator counts in its own terms, 0.011 / 0.019 of a mT of these sensors; `fit.cpp` turns
  the lever into those where it hands it over), `smooth=` (the least share a new round has in the readings that are fitted: 1 none;
  weak readings are averaged over rounds, strong ones not at all, MagLocator's way), `floor=`
  (mm: a lower fit is refused, the glass is in the way), and "learn" (the held strength
  forgotten). The status file's `levers` line shows them as they are.
- **Where the probe is on the picture** is Hubba's to say, once, for the pointer and for the
  light alike: the levers `map=` (six numbers: the picture's pixel from the fit's x and y),
  `plane=` (three: where the glass is; the probe's height is its z less that) and `strength=`
  (the magnet's, held and not learned). The desktop's calibration measures them
  ([desk/calibrate.py](desk/calibrate.py)); without one they are the nominal place and a
  flat glass. The fit's line to the desktop carries the pixel and the height, and the file
  `/run/hubba/magnet` has the same with the probe's lean, fifty times a second, for any
  other program (the Testolomew app).
- **The probe over time is Testolomew's tracker** (`magfit/MagTracker.cpp`, compiled where it
  lies, told about every round of the TMAGs' fit): a Kalman filter through the fits, the
  probe's point `tip` mm down its shaft, the cursor on the glass straight under that point
  or where the shaft points ("aim"), a "1 euro" filter whose pace falls off smoothly with
  the point's height, and a lock that holds a resting cursor still. Its levers are
  Testolomew's tracking page's, by the same names (`track NAME=VALUE` to `fit_say`; the
  Settings app's Tracking page). Two defaults are Hubba's: the cursor under the point with
  no tip, and the rest lock's band at 2 of its sigmas (Testolomew: 3). **Measured on a
  recorded session of the real sensors** (a hundred rounds a second, replayed through the
  fit and the tracker on the recording's own clock): the fit by itself leaves a resting
  cursor scattered by 0.37 pixel; the tracker with a band of 3 holds it to 0.09 and runs
  2.4 pixels (57 ms) behind a moving one; with 2, 0.21 pixel and 0.2 pixel (4 ms) behind.
  The fit gets half of each new round of readings (`quick=`), where the presence is judged
  on the well averaged ones: between the two rows of sensors that took the cursor from
  50 ms behind an unsmoothed fit to 10.
- **The probe's light** (`fit.cpp`, the last third): Testolomew's cursor of the breadboard's
  LEDs, the same code (`probeled/ProbeLeds.cpp`: the bell, the colour schemes with height
  the first, the comet, the touch ring, bloom, sparkle, pulse), with the picture as the
  breadboard and a "hole" two pixels by two. The fit's thread renders it every round;
  `desk.h` lays it over the X screen before the dimming, so the brightness budget holds for
  it; the desktop hides the pointer's arrow while the probe has the pointer. Its levers are
  Testolomew's by its menu's names (`glow NAME=VALUE` to `fit_say`; `glow list` in the `say`
  file lists them): the Settings app's Light page. **Why two files of Testolomew are copied
  at build time** (the Makefile's `probeled/`): its LED arrays are sized for 512 LEDs by a
  `#define` that cannot be set from outside; the copy raises that one number. Every pixel
  its own LED took 2.4 ms a round on the board; the two-by-two cells a quarter of it.
  **Not done:** the light over Hubba's own patterns (only over the desktop).
- **What the TMAGs' fit does by itself** is the locator's (its `MagLocator.h`): a magnet is
  there when two sensors read the presence level; with none there each zero follows its
  sensor's drift (twenty seconds); readings that fit nothing are held half a minute, two if
  three sensors read them plainly, then followed out. "fit log N" in the `say`
  file writes the next N rounds' readings to `/run/hubba/tmag.log`, for trying the fit on
  them away from the board: a row "T seconds" and each sensor's own x y z, not zeroed; and a
  row "Z" before the first and after the last, the zero the fit was taking off just then
  (each sensor's x y z in the fit's frame, as the locator's array has it). The calibration starts
  one and keeps the file (`desk/README.md`).
- **The life of a zero** (the sixteen; `fit.cpp`, "the probe's holder" and "the earth's field").
  A zero is what a sensor reads with no magnet near: its own offset, and the earth's field
  through it as the thing is held just then. It is taken off every reading, and this is who
  makes one and who moves one:
  1. **A start**: the mean of the first 64 rounds, held against the zero kept from before
     (`data/dock.zero`). The same but for what all moved by alike: the probe is away. The
     holder's field over it: the probe is in its holder, and that field comes out when it is
     taken up. Anything else: something magnetic is there, and the kept zero is used.
  2. **A zero asked for** ("fit zero" in the `say` file: the Settings app's Re-zero, a button
     held). Since 2026-12-28 it is held against the kept zero as a start's is, so it may be
     asked for with the probe in its holder (until then it took the probe for away: taken
     up, the fit was 105 mm off or there was no pointer). "fit zero away" is the old meaning,
     the probe away whatever is kept: the way out if the kept zero is itself wrong.
  3. **The locator, between zeros** (not ours: `MagLocator.cpp`, `keepZeros`): with no magnet
     each zero follows its sensor's drift; under a fit it holds; readings no fit explains are
     held ten seconds to two minutes and then followed; its audit mends a single sensor's
     zero from the fits of the others, over minutes.
  4. **The holder's rules**: what the zeros have taken of the holder's field comes out at
     any sign of a magnet; at rest in its holder the probe gets a zero by itself (after 20 s,
     then every minute), and so does the probe away with nothing showing (30 s, then every
     minute; put back if the probe came into it). The field of each docking is measured at
     its first zero there, and since 2026-12-28 again whenever a sensor by the holder reads
     0.02 mT another from one such zero to the next ("dock nudge="): the probe has shifted
     in its holder, as it does when the thing is carried with the probe in it. Until then
     the shift stayed in the zeros when the probe was taken up: a twentieth of the field,
     0.037 mT at the nearest sensor, and the pointer 1.9 mm off beside the holder.
  5. **Parked**: a fitted magnet more than 12 mm over the glass that hangs still for half a
     minute is an image, not a probe, and a zero is taken. Still, since 2026-12-28: its
     place a second at a time has not been in two places two of the fit's own bars apart
     (a millimetre at the least). It was 4 mm either way, and a hand held a wand that still.
     Not over the glass with the magnet more than 50 mm above the sensors (2026-12-30; below).
     Levers "park=" (seconds, 30; 0 never), "park still=" (mm, the least: 1) and "park over="
     (mm above the sensors, 50; 0: at any height).
  6. **The earth's field** (2026-12-28). Turned in the hand, every sensor's share of the
     earth's field changes alike, by up to 0.08 mT: as much as the probe reads over the
     glass's middle. Nothing knew: on the sensors made of numbers a turn of 0.02 mT put the
     pointer 6 mm off and one of 0.05 took it away for as long as the probe stayed. Now what
     all sixteen read alike beyond their zeros and the fitted magnet (the middle one, each
     axis) is kept and taken off every reading before the fit has it. It is followed only
     while the tilt sensor says the thing turns (each 3 degrees by its rate of turn opens
     it for 2.5 s) and for 2.5 s of the first fit after it was followed with none to go by;
     lying still, nothing of this moves a reading (the panel's recording of 2026-12-28 goes
     through the fit round for round as it did before). With no tilt sensor answering,
     nothing is followed. Lever
     "earth follow=" (the share a round, 0.3; 0: off). The status's fit line ends in
     "(earth x y z mT)", with ", followed" while it is.
  7. **The zero kept** for the next start is written only when it is known to be right
     (the probe in use over it; a start's, by the kept one; one taken by itself with the
     probe lying in its holder, over zeros that were known), a minute from one writing to
     the next. Until 2026-12-28 five seconds of "the probe is in its holder" proved it, and
     zeros wrong by the holder's field show exactly that.

  **What is still not kept right:** a probe left lying BESIDE the panel (110 to 150 mm from
  its middle, 0.03 to 0.05 mT at the nearest sensors) is taken into the zeros by the
  locator's rule after its hold, or by a zero by itself where it reads under the presence
  level: on the sensors made of numbers, four minutes of that 120 mm out leave the pointer
  3.6 mm off for as long as the probe is then in use, where a minute leaves it right. The
  panel's own recording of 2026-12-28 has the zero at S1 0.035 mT off through a minute of
  play (5,839 held fits leave 0.034 to 0.037 mT at S1 over the zero then in use, and 0.012
  to 0.028 over the one the locator came to half a minute after the probe had gone; how it
  came to be off is before the recording began). In its holder the probe's field is known
  and comes out again; beside the panel it is not. And each sensor's gain: four of the
  sixteen read 10 to 50 % off the table (the audit says so in the journal), which is
  1.7 mm on average and no zero mends it.
  `check_tmag` has all of it under "the zeros keeping themselves": each case with the
  pointer's error as it is now and as it was.

  **Moved** (2026-12-29; `fit.cpp`, "moved". NOT TRIED ON THE PANEL: the sensors made of
  numbers, and its bars held against the panel's recordings of 2026-12-28). When the tilt
  sensor's force or rate of turn says the thing has been moved, or "fit moved" is said (a
  relay's coil held in or let go), a fresh zero of each sensor is taken from the first
  steady half second at rest with no probe in play: lying in its holder, or away by the
  shape of what is read (a plane across the two rows is the bench; a bump is a magnet). It
  is kept beside the earth's term, each sensor's own, and the locator's zeros are left
  alone. Slid across a bench whose field slopes by 0.03 mT, the wand over the glass a
  second later was 6.9 mm off and is 0.4. The status's fit line counts them ("3 fast") and
  says "moved" while one is owed. `check_tmag`: "moved".
  Held in a hand the tilt sensor never rests (his, 2026-12-28: 0.03 to 0.11 g from one look
  to the next), so it is the sensors' own steadiness that says "at rest" (2026-12-30): the
  tilt sensor only begins the count again for a move beyond a hand's own ("moved hand g=",
  0.2; "moved hand dps=", 20). Carried and then held, the wand was 3.6 mm off and is 0.5.
  And the park rule (5.) no longer takes a magnet over the glass when it is more than 50 mm
  above the sensors ("park over="; 0: at any height, as it was): there the fit's own scatter
  is more than a hand's sway, and a wand swaying by a millimetre and a half 60 mm up had a
  zero taken under it within the minute. It is the magnet's height above the SENSORS that
  is counted, not above the glass: the scatter goes by how far the magnet is from them. The
  sensors made of numbers have the glass 10 mm up, so 50 is the 40 over the glass that was
  tried there; his glass is at 15.9, and 50 is 34 over it.

  After a review of all of that, the same night (2026-12-30; each has its line in
  `check_tmag`, and each line fails with its rule taken out):
  - **A tap is no move.** The wand tapped on the glass jolts the tilt chip: the panel's
    recording of 2026-12-28, the thing flat on a desk, has the force 0.04 to 0.25 g off in 6
    of 228 looks through a minute of use and in none of 202 after it. Each was a move, and
    the next rest of the wand 100 mm over the glass was taken into a zero (0.02 mT of the
    wand: 2.4 mm off through twelve taps where it had been 0.6). While a fit holds the probe
    in use, and for a second after, the force sets no latch ("moved in use=1", as it
    comes; 2: any jolt is a move, as before this; 0: nothing is, a turn neither). A turn
    still does: the rate
    beyond a hand's own ("moved hand dps="), or the earth's 3 degrees. What that gives up: a
    slide under the wand with no turn in it is no move, and waits for the locator as it did
    before (6.9 mm again where the first night's rule had 0.6).
  - **The doubt is off** ("fast heal=0" as it comes; "fast heal=1" is the first night's). A
    zero taken with the probe away was doubted until the probe had been in use, and while it
    was, any steady change of a bench's shape was taken too: meant for a far probe going,
    it took the wand coming just as readily. Slid, the zero taken rightly, the wand pausing
    a second 100 mm up on its first way in: 3 mm off, and 2 mm for as long as it was in use
    with breaks under half a minute. Off, that is 0.7. What it gives up: slid with the wand
    hanging 100 mm over, the wand is in that zero until the older rules take it out (3.5 mm
    where the doubt had 1.3).
  - **In its holder**, the plane is laid through the sensors the holder reads under 0.05 mT
    (0.03 until now). His holder as taught had exactly two of those in its own row, the
    nearer at 0.0275: taught a tenth stronger, no zero was ever taken there.
  - **"fast zero=0" is the fit of 2026-12-28 to the last digit** (twelve quarter hours of
    made-up use, with a holder and without, round for round against the source of that
    day), and gives back every fast zero taken since the last zero of them all: a wrong
    one is undone by the lever. (What those zeros were taken with stays, or they would be
    wrong by it.) It is back on at the next start: the settings do not keep it.
  - **A step that was said** is not taken where a sensor's is beyond the bar ("fast away=",
    0.15 mT; a coil's own is 0.1). Still not kept out: a wand that comes to hang where no
    fit holds it in the two seconds after the saying, and reads under the bar (at the edge
    of reach: 0.07 mT of it in the step, 10 mm off). No shape tells it, for a coil's field
    is a bump too.
  - **A zero by itself in the holder waits for the thing to rest**, ten seconds at the
    most, counted from when it was first held off. Counted from when it fell due, a thing
    picked up half a minute after its start had it begun in the middle of the carry (the
    move itself makes it due), and the pointer was 8 mm off when the probe was taken up.
  - **The tilt chip's rate of turn is counted from what it reads at rest** (the earth's
    rule keeps that). Counted from nothing, a chip standing at 20 degrees a second, which
    an MPU may by its sheet, was turning in every round, and no zero was ever taken.
  - **The status's fit line** is whole: `hubba.cpp`'s line for it was 240 letters and is 360
    (`fit.h`, FIT_REPORT_MOST; the longest there is is 328). Nobody reads that file by a
    length. ", moved" is said beside a fitted magnet too.

  **Still not kept out** (the sensors made of numbers, 2026-12-30; neither is in a line of
  `check_tmag` that asks for it). The thing turned by five degrees while the wand is in
  use, and the wand then resting 100 mm over the glass: a turn is a move, every half second
  before it had the wand in use, so there is none to hold the next against, and the wand
  is taken as a bench would be. Twelve such uses: 2.4 mm off on average where "fast zero=0"
  has 1.3. Held in a hand, that is how the thing is used. "fit moved in use=0" keeps it
  out (1.3: nothing of the tilt chip is a move while the wand is in use), and then a slide
  with a turn in it under the wand is no move either (3.6 mm when the wand has gone, where
  it is 0.7); "fit fast away=0" keeps it out too (1.3), and with it every fast zero
  with the probe away. `check_tmag` has a line for each setting of "moved in use=", with
  both figures in it, to be tried on the panel. And the wand come to hang where
  no fit holds it as a relay is said, under the bar: 10 mm off at the edge of reach, no
  pointer 60 mm over the glass (4.5 mm with "fast zero=0", the coil's own field).

  The levers of all this, as they come ("fit ..." in the `say` file; said by hand they
  last until Hubba stops): "moved g=0.03" and "moved dps=2" (the tilt chip's force and rate
  of turn another by this much within half a second: a move; 0: not by that), "moved hand
  g=0.2" and "moved hand dps=20" (beyond a hand's own: the count begins again; 0: at the
  two before), "moved in use=1" (what of the tilt chip is a move while a fit holds the wand
  in use, or did in the last second: 2, any jolt; 1, a turn, and the force alone is a tap;
  0, nothing), "fast zero=0.5" (seconds a fast zero is the mean of; 0: none of this),
  "fast away=0.15" (mT no sensor reads beyond its zero; 0: never with the probe away),
  "fast bump=0.006" (mT off a plane, rms: more is a magnet), "fast steady=0.010" (mT
  between a window's halves), "fast odd=0" (sensors left out of the shape), "fast heal=0",
  "park over=50", and "fit moved" itself.
- **The sensor positions are a copy**, eight lines in `fit.cpp`, from
  `magarray/MagArrayConfig.h` (the WigLEDmag's rows, the board by itself). That header pulls
  in the board's pins and sensor drivers and does not compile anywhere else.
- **Where the answer goes:** one line of `/tmp/hubba-status`. Nothing is drawn on the panel
  and the menu knows nothing of it.
- **With no magnetometer board:** `./check_fit --send` is one made of software. It prints a
  port and sends rounds to it 53 times a second (a magnet going round, after eight seconds
  of none); `sudo ./hubba --fit` that port reads them. Start `hubba` within those eight
  seconds, or its zero is taken with the magnet there.

## What is checked

| Check | Where | What it shows |
|---|---|---|
| `make check` (`check_model`) | Mac and board | `main.cpp`'s start-up on the board layer: the confirm command, the config write and the frame reach PRU0 byte for byte through the ring; VSYNC is sent while the scan is parked, three passes after the frame; DCLK's level is carried in every byte; the rates become the right cycle counts; `list`, `save` and `controls` over the serial port; the files |
| `make check` (`check_fit`) | Mac and board | made-up frames for a known magnet, through a pseudo-terminal into the fit thread: found to 0.5 mm, followed along a line to 1 mm, the strength measured to 3 % |
| `sudo make check-pins` | board | the firmwares, on the real pins, read back through the GPIO registers: see below |
| by hand | Mac, model | `tools/knob.py` (list, set, presets, save), `tools/grab.py`, `tools/send_video.py` against `./hubba` |
| by hand | Mac to board, over USB | the same three tools against the board's `/dev/ttyGS0`: `knob.py` lists all 229 lines, sets, saves; `grab.py` reads the picture back; `send_video.py --budget 0` held 92.6 frames a second for eight seconds and "the panel holds exactly what was sent" |
| by eye, through the desk camera | board and panel | colour bars (all eight bars and the grey ramp right), the white chip test (even, five sends running), patchwork and other show patterns; the same again at three times the brightness (which sagged the panel's supply: do not repeat it without Kevin); CTRL driven low, high and left floating; a restart of the board, after which a pattern came up by itself |
| by hand | board | `./hubba` at 25 Mbit/s through life, RPS, spirals, plasma and fire, with `check_fit --send` feeding the fit at the same time (the numbers in the table at the top); `save`; `controls`; `park` and its `t` test of all 14 pins; the PRUs stopped and the pins at rest after SIGTERM, after its terminal was taken away, and after `kill -9` followed by a one-second run; no complaint in the kernel's log |
| by film from the desk camera | board and panel | three restarts of the board, the moment the picture froze and the moment one came back: 23.0 s, 16.2 s with the boot menu's wait gone (that start's pattern grew from nothing: the first change on the film, which agrees with Hubba's own log line), 8.9 s with Hubba started early. After the early start: the picture right (phase swirls, the next of the boot cycle), `knob.py` answering from the Mac, the fourteen panel pads and CTRL as they are with a late start, the count of starts written, ssh up, no service failed that had not failed before |
| `sudo python3 probe/rate.py 45` at 28,000 kbit/s | board and panel | 27.778 Mbit/s, 9 cycles a symbol: 108.7 frames a second with life, load and swap 8.35 ms (8.15 to 8.51), the ring never dry, the scan parked 74 µs at most; the picture right through the camera |
| `sudo python3 probe/rate.py 60` | board and panel | life at speed 1000, the service as started at boot. At 25 Mbit/s: 99.8 frames a second, load and swap 9.12 ms (8.97 to 9.29), the ring never dry in a quiet minute, the sender kept from it 0.17 ms at most (it lasts 0.66), the scan parked 68 µs at most. (Starting programs over ssh is another matter, at either rate: see the limits.) At 19.2 Mbit/s: 79.3 frames a second, load and swap 11.62 ms. The picture looked right through the camera at both |

`check-pins`, which passes in full, sees every edge only at slow rates (Linux can look at
the pins every 0.25 µs at best, and is held up for 20 to 100 µs now and then):

- **Data stream at 5 and 2 kbit/s:** all 64 edges, the pins holding the byte that was sent
  before and after each, the edge half a symbol after the data, DCLK never moving with the
  data. Both edges and rising only.
- **Data stream at 10 to 31.25 Mbit/s:** a million symbols take the right time (10.015
  cycles each at 25 Mbit/s, 10.011 by the count of instructions), the ring never runs dry,
  and every one of some 170,000 looks at the pins shows a byte that was sent.
- **Scan, slowed to a 200 µs GCLK period:** two passes; the address counts 26 down to 0;
  513 pulses in every row; the last one long; GCLK low either side of an address change;
  nothing while parked. (Run again, and passed, on the pins of 2026-12-11.)
- **Scan at 25 MHz:** a pass takes 598.7 µs, 149,476 PRU cycles against 149,457 by the
  count, with 0.75 µs of it parked: 1670 passes a second.

**Not checked:**

- A cold power-on's time to the picture (the three timed starts were warm resets), and a
  start with the other things now on the board running (an X desktop was being installed
  as this was written).
- (The line that logs a stop of the scan has run on the board since 18:08 on 2026-12-11:
  22 stops of 2 to 31 ms in twelve minutes while packages were being installed and
  programs built there, none in the quiet stretches.)
- The panel at 25 Mbit/s with a still test picture (colour bars, the chip test). Only life
  has been on it at that rate, and it looked right; Kevin's brightness was too high then
  for a picture that lights the whole panel. And any rate for longer than a few minutes.
- GCLK read back high 41.8 % of the time with the panel wired, where the firmware makes
  47.7 %. Not looked into; the picture is right.
- The LAT and CTRL move to P2.35 and P2.36 has not been through `check-pins` (the panel
  was wired first). The picture itself vouches for LAT.
- The shape of the edges at 25 MHz on real wires. There is no scope: at full rate only
  timing averages and pin states are known, not single edges.
- With the data rate at 9, 12 and 14 cycles a symbol comes out up to 0.7 % slow while Linux
  feeds the ring. Why is not known. With the ring filled first and left alone, the pace is
  right to within the 2 µs the measurement can tell.
- A real encoder, buttons or pot on these pins. The pins were read with nothing on them.
- A real magnetometer board: its frames, its sensors' true places and turns.
- A serial monitor on the USB port, with someone at the menu's keys.
- Hours of running.

## The board, as measured (2026-12-10 and 11)

PocketBeagle 2, Debian 13, kernel 7.3.5-arm64-k3-r13 (PREEMPT_RT), four cores at 1.4 GHz.

- **PRUs:** found by name, `30074000.pru` (PRU0) and `30078000.pru` (PRU1), in
  `/sys/class/remoteproc/remoteproc*/name`. Their numbers were 2 and 3 on 2026-12-10 and are
  0 and 1 since Hubba's service loads their driver first: 2 and 3 are the M4 and the R5 now,
  so never address a PRU by number. Firmware by name from
  `/lib/firmware`, started and stopped through `state`. 250.004 MHz. An ELF with no
  resource table is accepted.
- **Shared RAM:** `0x30050000` from Linux, `0x10000` from a PRU. Only the first 32 KB hold
  what is written. Linux stores at 14 to 16 ns each; a read is 241 ns.
- **Instruction costs,** in cycles: ordinary instructions, `jmp` and taken branches 1;
  hardware `loop` 1 to set up and nothing a turn; `lbbo` of 1 or 4 bytes 3, of 8 bytes 4, of
  16 bytes 6; `sbbo` of 4 bytes 2. A `loop` with a count of 0 runs for ever; counts are
  16 bits. (`probe/costs.asm`, `probe/costs2.asm`.)
- **Pads:** at `0xF4000` + offset, writable while running. Bits 0 to 3 the mode, 16 pull
  off, 17 pull up, 18 receiver on. The pads are `0x08214007` as found.
- **GPIO:** GPIO0 at `0x600000`, GPIO1 at `0x601000`; for a line's bank of 32, direction at
  `0x10`, set `0x18`, clear `0x1C`, the pin's level `0x20`, each + `0x28` a bank. The level
  follows the pin whatever drives it. Driving a pin through these works.
- **Which PRU bit is which pin:** found by `probe/walk.py`; the result is the `PINS` table.
- **ADC:** the kernel sees an AD7291 (BeagleBoard's page says an MSPM0 microcontroller plays
  that part), `/sys/bus/iio/devices/iio:device0/in_voltageN_raw`, 12 bits for 0 to 3.3 V,
  0.6 ms a read. Input 0 is P1.19, 1 is P1.21, 2 P1.23, 3 P1.25, 4 P1.27, 5 P2.35,
  6 P1.02, 7 P2.36. (The kernel calls P2.02 "AIN6"; it is not.)
- **Serial:** `/dev/ttyS7` is P1.30 (TX) and P1.32 (RX). `/dev/ttyGS0` is the USB port.
- **The kernel's tick** holds any thread up for 20 to 70 µs, 250 times a second, even one
  at real-time priority alone on its core.
- **The board's clock** was two weeks slow, with no network to set it by.
