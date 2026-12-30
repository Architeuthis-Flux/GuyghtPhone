# The microcontroller build (RP2350)

> **Who this is for.** You were handed one of these panels and want light out of it today. You need one
> Waveshare RP2350-Plus, about twenty wires and a supply for the panel. You don't need Linux, sensors or a case.
>
> **What you end up with.** The panel showing patterns of its own, an on-screen menu, and pictures or video sent
> from a computer over USB.
>
> **Start at** [Wiring](#wiring), then [Build and run](#build-and-run), then [Bring-up order](#bring-up-order).
> The rest of this long page is reference, so read it when you need it.
>
> **Where this fits.** This is the first build of Hubba, where one RP2350 board drives the panel directly. It's the
> quickest way to light one of these panels and it's where I worked out the panel's own behaviour, so the
> sections about the panel (its chips, connector, signals, supply, brightness and gain) are the reference for the
> handheld too. The handheld's own wiring is in [build-hardware.md](build-hardware.md). This page is the
> working README of that build as it stood on 2026-12-11. Below this note the facts are as they were that day,
> and only the wording has been gone over since. [rp2350-wiring.html](rp2350-wiring.html) beside it is
> its wiring page. Build it with PlatformIO from the repo's root (`platformio.ini`, `src/`).

# Hubba

This is a driver for surplus 160×135 P1.25 LED modules (PCB `C-H1.25F1010M6227D160135PV01.3`) on a
Waveshare RP2350-Plus.

**Status: throwaway bring-up firmware, running on the first panel.** It drives the panel,
takes USB video and shows its own patterns. The real driver and the SPI and parallel inputs
still have to be designed, from the table at the bottom. There's an on-screen menu now (see
On-screen menu). It was written before its encoder and buttons were wired, so it hasn't been
tried with them yet.

**There's a build for the PocketBeagle 2 in [Beagle/](../Beagle/README.md).** It's this same `src/`,
unchanged, on that board's two PRUs, for higher frame rates and with a magnet fit beside it.
That build is the one that became the Guyght Phone. Its wiring, build and status are in that folder's
README, and everything below is the RP2350 build.

## The panel

| Part | What it does |
|---|---|
| 50× MBI5353GFN | 48-channel PWM LED driver with frame memory ([datasheet](https://datasheet.lcsc.com/datasheet/pdf/8c02ad96ad2fdfb45491dfad06f23745.pdf?productCode=C261128)) |
| 74HC245 (UW1–5) | input buffers |
| 74HC138 (UA/UB/UC) | row address decoders |
| MBI5908 (QA/QB/QC) | row switches |

There are five bands of 27 rows, with one DATA line each and 10 chips (160 columns) per band.
The SPI group on the connector probably leads to the flash footprints (UF1, UF2), which aren't
populated. That's read from photos and hasn't been traced, so leave it unconnected.

## Wiring

The drawing, wire list and pre-power checks are in [wiring.html](rp2350-wiring.html) (open it in a browser).
You don't need a multimeter for the checks there, because a wire on GP26, a wire on GP27 and the
`meter` command turn the board into its own continuity tester.

| FPC pin | Signal | GPIO |
|---|---|---|
| 1, 3, 5, 7, 9 | DATA1–DATA5 | GP0–GP4 |
| 23 | LAT | GP5 |
| 21 | DCLK | GP6 |
| 25 | GCLK | GP7 |
| 11, 13, 15, 17, 19 | A–E | GP8–GP12 |
| 26 | CTRL | GP13 |
| 10, 12, …, 24 | GND | GND (connect several) |
| 2, 4, 6, 8 | CS, SPCK, MOSI, MISO | not connected |

The controls for the on-screen menu, when there are any (see On-screen menu), go on GP14 to
GP21, each a switch to ground. The slide pot is on GP26 (see Slide pots).

Before anything is powered:

- **Which end is pin 1.** The eight ground tails are all connected to each other. Counted
  from the silkscreen 1 they're 10, 12, … 24. If they turn up on 3, 5, … 17 the count
  is from the wrong end (pin n is really 27 − n).
- **J1 polarity.** The photos don't show it. The J1 blades connected to FPC tail 10 are
  ground, and the others should connect to the striped (+) end of a tantalum capacitor.
- **Supply about 4.2 V, current-limited to 2 A.** The 74HC245 inputs need 0.7 × VCC for a
  high, and the RP2350 gives 3.3 V, so 5 V is out of spec without a 74HCT245 in between.
- **Series resistors, 100–220 Ω, in each signal line** if you have them. They stop the
  RP2350 back-feeding the panel through the buffer inputs when the panel is off, and tame
  ringing on jumper wires. Keep DCLK and GCLK short.
- Power the panel before, or together with, the RP2350.

## Build and run

From the repo's top folder, where `platformio.ini` is:

```bash
pio run -t upload
```

```bash
pio device monitor --raw
```

For the first upload, hold BOOT while plugging in USB.

**It's overclocked to 200 MHz.** `platformio.ini` has `board_build.f_cpu = 200000000L`. The
RP2350 is rated for 150 MHz, and this is the Arduino core's own 200 MHz setting for the
board. That's a third more work in a frame for the patterns that are at the processor's limit.

- **Why 200:** it's the only step up that divides exactly into both of the panel's clocks.
  GCLK at 25 MHz is the clock over 8, and the data at 20 Mbit/s is the clock over 10. (At 150
  GCLK was exact and the data was the clock over 7.5, made of uneven steps.) The core also
  offers 225, 240, 250, 276 and 300 MHz.
- **Checking it took:** the PANEL page's second status line ends in `CPU 200 MHz`.
- **Going back:** delete that line, or make it `150000000L`, and upload.
- **If a build won't start:** hold BOOT, tap RESET, and upload a slower one. An overclock
  that's too much shows up as a board that doesn't come up on USB, or hangs.
- **Not run on the board yet** (2026-11-29). It builds, and the firmware takes its dividers
  from the clock it finds, so the panel's timing should be unchanged. The copy of the core
  this was built against leaves the core voltage at its stock 1.1 V.

The firmware shows a full-screen menu in the terminal. It needs a raw monitor for colour
and arrow keys (`--raw`, also set in `platformio.ini`) and a terminal of at least 80 × 24.
Press `r` if the page doesn't appear.

On boot the firmware writes the config, loads a uniform dim white frame and starts
scanning. If the panel was powered after the RP2350, run **re-init panel**.

(The `known-good/` folder that the next three paragraphs talk about is in my working copy, and I haven't put it
in this repo yet.)

To roll back, `known-good/` holds the last line-console build, saved just before the menu
replaced it. Drag its
`firmware.uf2` onto the board in BOOT mode. Its `main.cpp` is the matching source.

The build before the knob pages (2026-11-29) is in `known-good/before-knobs/`, with its
`firmware.uf2` to drag on and the `src/`, test and README it was built from.

The first build with the knob pages, at 150 MHz and before the wider ranges and the presets,
is in `known-good/knobs-150MHz/` in the same way. The build before the on-screen menu and the
six new patterns is in `known-good/before-screen-menu/`, and the one before the second way of
settling and the presets without a fixed number in `known-good/before-settled-and-presets/`.

As for what has run on the board, the build of 2026-11-29 16:21 has at least (the on-screen
menu's keys, the six new patterns, 200 MHz), since there's a video of the panel from it. How
much of each was looked at isn't recorded. Nothing after it had run when this was written.

There's a host check of the bitstream encoder, the meter's verdict, the menu, the knobs, the
pot and the automata. It needs no hardware and takes a minute or so with `-O2` (many minutes
without):

```bash
c++ -std=c++17 -O2 -Isrc test/check_encode.cpp -o /tmp/hubba_check && /tmp/hubba_check
```

The next one is `src/main.cpp` itself, run on the computer against a stand-in board. Keys go
in and pages come out of a pretend serial port, the flash is a file, the ADC has a pot that the
test slides, and the test can pull the encoder's and buttons' pins low. It starts a blank
board, restarts it, starts one as the build before left it, and works the on-screen menu
through those pins. It sets every setting to something other than its default, saves, starts
the board again and looks for all of them. It also saves to a flash that takes nothing and to
one that takes it wrong, and it fills sixty presets. It doesn't cover the panel, timing or the
two cores running at once.

```bash
c++ -std=c++17 -O1 -Wno-format -Itest/sim -Isrc test/sim_main.cpp -o /tmp/hubba_sim && /tmp/hubba_sim
```

It needs `src/panel.pio.h`, which `pio run` makes. `/tmp/hubba_sim look` prints some pages as
the terminal would show them.

And this is the same stand-in board behind a serial port of its own, for trying the menu and
`tools/knob.py` with no board on the desk:

```bash
c++ -std=c++17 -O1 -Wno-format -Itest/sim -Isrc test/sim_port.cpp -o /tmp/hubba_port && /tmp/hubba_port
```

It prints the port's name and runs until Ctrl-C. In another terminal, `screen` on that port
shows the menu (press `r` to draw it), and `python3 tools/knob.py --port` that port works the
way it does on the board. It keeps nothing when it stops.

## Bring-up order

Change one thing at a time and write down what the panel does.

0. **Pins alone, no panel** (logic analyser or scope, if you have one). This is the only
   check of the signal side before power-up. Slow things down first: GCLK 500, data
   rate 100, then **re-init panel** to trigger on. Expect:
   - LAT high across exactly 1 DCLK edge at the end of each 480-bit group, and across 3
     for VSYNC
   - 513 GCLK pulses per row, the last one stretched
   - A–E counting 26 down to 0, changing only in the gap after the stretched pulse
   - GCLK paused around VSYNC
1. **Anything at all?** Expect the whole panel dim white. If it's dark, try in this
   order: re-init panel, CTRL low, CTRL high, DCLK edges rising only, level 16384,
   current gain high. Note the supply current.
2. **Bands.** DATA line 0 … 4: which band lights for each? Back to "all" to undo.
3. **Rows.** Row address 0, 1, 26: which row inside each band? Back to "scanning" to
   resume. Then scan row 0: which row lights when scanning? (Rows are addressed 26 down
   to 0, so the guess is the row that address 26 lit.)
4. **Chips.** Chip 0, chip 9: which 16 columns? Back to "all" to undo.
5. **Channels.** With chip 0: output 0, output 15: which column inside the chip's 16?
6. **Colours.** Colour red, green, blue: does each give its own colour?
7. **Grey scale.** Everything back to "all", ramp on: a smooth left-to-right ramp means
   bit order and depth are right.
8. **Speed.** Raise GCLK (up to 25000 kHz) and data rate until it breaks, to find the
   margin on this wiring.

## Menu

The menu has three sections of pages. **Tab** goes round them, Shift+Tab the other way.

| Page | What is on it |
|---|---|
| PANEL | the bring-up settings: timing, config registers, pins, the chip test. This page used to be the whole menu |
| GENERAL | two pages. The first: knobs for every pattern, the slide pot's, the on-screen menu's. The second: the presets, and **save settings** |
| the pattern showing | that pattern's own knobs. The page changes with the pattern, so it follows what the panel shows. The spirals have more knobs than a page holds, so theirs is two: the knobs, then the actions and presets |

A section with more items than a page holds runs over two pages, and the split falls where a
group of items begins, so no group is cut in the middle.

Up/Down select an item and go round the page, so up from the top is the bottom. Left/Right
change it. A list of choices goes round as well (after the last pattern comes the first). An
amount stops at its ends, so brightness can't go round from nothing to full, and the current
gain can't go round from low to high. Typing a number then Enter sets an exact value, and
speed, gamma and the `gap` knobs take a decimal point. For a negative number (`plasma x`,
`tint drift`) type the digits and then `-`, which flips the sign of the number being typed.
With nothing being typed `-` is the brightness key, as usual. CTRL and the raw LE command
only act on Enter.

Under the items, one line says what the selected item does, how far it goes and where it
started. Below that are how fast the pattern is really running and what the slide pot is doing.
On the PANEL page those two lines are the config registers and the timing, ending in the
clock the processor is running at (`CPU 200 MHz`).

While you're pressing keys the page redraws up to four times a second, so those two lines
follow what's happening. The redrawing stops as soon as a tool (the video sender, `grab.py`,
`knob.py`) talks to the board, and starts again at the next key. A green note clears after
five seconds.

These keys work wherever the selection is, for use from any serial terminal:

| Key | What it does |
|---|---|
| Tab, Shift+Tab | the next page, the page before |
| Space | the next show pattern (the reset button's list) |
| `<`, `>` | speed: the next slower or faster of 0.1, 0.2, 0.5, 1, 2, 5 … 10000; below 0.1 it's stopped |
| `+` (or `=`) | brightness up a quarter (the **level** item), to 65535 at most |
| `-` | brightness down a fifth, to 16 at least |
| `g` | the drivers' current gain: low, or high (three times the LED current) |
| `n` | start the pattern showing afresh |
| `z` | the selected item back to its default |
| `r` | clear the screen and draw the page again |
| `j` `k` `l` `h` | the on-screen menu's encoder turned a click each way, pushed, and its back button (see On-screen menu) |

Three seconds after a brightness or gain key the PANEL settings are saved, so the brightness
and gain are the same after a restart. Saving blinks the panel once. For an exact brightness,
select **level**, type the number and press Enter, then run **save settings**. Nothing else
is saved automatically, so a speed set with `<` and `>` is gone at the next restart unless you
run **save settings**. See What is kept, below.

The PANEL page:

| Item | Meaning |
|---|---|
| pattern | chip test (addressed by chip, shaped by the CHIPTEST items), orientation, colour bars, plasma, rainbow, fire, sweep, USB video, saved image (the stored picture), or one of the automata below |
| level | grey level of the lit elements in the chip test, and of full white in every other pattern, 0–65535 |
| speed | generations a second for the automata, 0.1–10000, or stopped; plasma, rainbow, fire and sweep keep pace (see Speed, below) |
| boot cycle | on: each start shows the next show pattern (see below). Off: each start shows the saved pattern |
| DATA line, scan row, chip, output | chip test: light only that DATA line, scan row, chip in the chain, or output |
| colour | chip test: light only red, green or blue |
| ramp | chip test: level rises with chip × 16 + output |
| band order, row order, chip order, output order, colour order | where pixels land, for every pattern except the chip test |
| GCLK, data rate | grey-scale clock (kHz) and data rate (kbit/s) |
| DCLK edges | data clocked on both edges (per datasheet) or on the rising edge only |
| CTRL | drive the CTRL pin low or high, or leave it floating |
| row address | freeze the row address, or let it scan |
| grey bits, PWM section, GCLK multiplier | config register 1 |
| current gain, fine gain | the gain fields of config register 2. Low is `0x0A00`, high is the chip default `0x0E00` (3×) |
| reg2 raw, reg3 raw | config registers 2 and 3 in hex |
| re-init panel | write config and frame again |
| all outputs on, all outputs off | the chips' test commands (confirm, then 11 or 12 edges) |
| raw LE command | LAT high for n DCLK edges: 3 VSYNC, 10 soft reset, 14 confirm |
| continuity meter | probe wires on GP26 and GP27 (see wiring.html): the LED lights when the probes are on the same copper. Any letter stops it |
| save settings | store every setting except the pins, and every knob of the other pages, in the board's flash; they load at each start and survive a firmware upload. It's at the foot of every page. It reads back what it wrote and says so: `Saved and checked: speed 2.5, level 4096, 12 knobs changed.` |
| factory defaults | erase the stored settings and knobs; the built-in defaults return at the next restart. The presets stay |

### What is kept, and by what

| | By itself | **save settings** | A preset |
|---|---|---|---|
| brightness (**level**) and current gain | yes: three seconds after `+`, `-` or `g` | yes | no: a load leaves them alone |
| **speed** | no | yes | yes |
| the pattern showing | no | yes, but with **boot cycle** on a start shows the next show pattern, not the saved one | yes |
| the knobs that shape pictures (every pattern's page, and GENERAL's from `restart after` to `tint drift`) | no | yes | yes |
| `gamma`, `animate from`, the pot's settings, the on-screen menu's | no | yes | no |
| the rest of the PANEL page: timing, registers, orientation | no | yes | no |
| which preset is picked; a frozen row address; CTRL | no | no: they start as they always do | no |

- **A save is read back.** After writing, the firmware reads the flash again and compares.
  The green line then names what was kept. If it doesn't match, a red line says which part
  didn't (`The settings did not read back off the flash as they were written.`) and nothing
  is reported as saved. `tools/knob.py --save` prints the same line.
- **A pot that's on a knob overrides what was saved for it.** At every start the pot sets its
  knob from where the slider stands, and what was saved for that knob is replaced. So with
  **pot sets** at speed, the saved speed doesn't matter. On *pattern's own* it does the same
  whenever the pattern changes, since its knob is then another one. A preset is the exception.
  After a load the pot is ignored until it's moved.
- **The brightness keys' own save takes the PANEL page with it,** so the speed and the pattern
  of that moment are written too. The knob pages aren't.
- **This was checked on the stand-in board (2026-11-29) and hasn't been on the real one.** All
  225 values the menu has were set to something other than their defaults and saved, and the
  board started again. 223 were back, and the other two are the two in the last row. Of those,
  the 182 that make a picture also came back through a preset, with the pattern and the speed.
  This is now part of the test in Build and run.

## Show patterns and the reset button

With **boot cycle** on (the default), every start shows the next pattern, so the board's
RESET button steps through them. The order is life, RPS turf war, spirals, patchwork,
squares, spirals white, vivid spirals, Brian's Brain, Langton ants, 1-D rules, forest fire,
fish & sharks, sandpile, crystal, phase swirls, generations, saved image.
(Plasma, fire and rainbow are still under **pattern** in the menu. They aren't in this cycle.)

| Pattern | What it is | When it starts afresh |
|---|---|---|
| life | Conway's Life, coloured by each cell's age. Starts from soup, a mirrored soup, scattered small shapes and spaceships, glider guns, or one long line | 10 s after it settles |
| RPS turf war | rock-paper-scissors. With three colours it's the classic in red, yellow and blue: yellow eats red, blue eats yellow, red eats blue. Its `rps colours` knob, which is the slide pot's while it shows, sets how many colours there are, 3 to 255 (the pot: 3 to 32); with more, each colour is eaten by the half of the ring ahead of it. A few 2 × 2 squares of a random colour go in every generation, or with `rps seed gap` once in so many seconds | after 12000 generations |
| spirals | the same game with 12 to 32 colours. Blocks, bands and spirals grow out of noise; the spirals are never allowed more than a quarter of the picture (the oldest dissolve into noise) and big one-colour areas fill with noise, so it keeps changing without settling or switching. Its mood wanders: every 10 to 30 s the look, the noise or the palette shifts a little | after 12000 generations, from noise |
| patchwork | spirals with every variation at once, each in its own drifting part of the picture. Smooth noise maps decide, place by place, the rule (diamonds, zigzags, squares), how far the colour wheel is turned, how strong the white and the dark bands are, and how wide: so there are patches of plain rainbow, of white-banded and pale colour, of dark-banded lines, and of thin vivid bands, flowing into each other | as spirals |
| squares | spirals kept to the eight-neighbour looks with 12 or 16 colours, which make squares where the four-neighbour ones make diamonds | as spirals |
| spirals white | spirals whose colours also drift to whitish: two bands of the colour wheel go nearly white | as spirals |
| vivid spirals | spirals with thin white and dark bands and full colour everywhere between | as spirals |
| Brian's Brain | cells fire, rest, then wait for exactly two firing neighbours | after 12000 generations, or 10 s after it dies down |
| Langton ants | two to four ants, each turning right on dark and left on its trail | after 12000 generations |
| 1-D rules | rule 30, 90, 110 and seven others, a new row at the bottom each generation | after four screens |
| forest fire | trees sprout on bare ground, lightning sets one alight, and fire crosses the forest behind a white front with embers cooling after it. Thick old forest is dark green, new growth bright | after 12000 generations |
| fish & sharks | predator and prey (Wa-Tor). Fish spread over the sea; sharks follow, thrive, eat the place bare and starve; the fish come back. Fields of one colour with the other colour working along their edges | after 12000 generations |
| sandpile | grains dropped on a table: four on one cell topple, one to each neighbour. From one place it grows a lace of three colours, the same left and right, up and down; from a few places, laces that run into each other | after 12000 generations |
| crystal | specks wander at random and stick to the crystal where they touch it, so it grows as branching fronds from a seed in the middle, a few specks, or the floor. Its colour moves round the wheel as it grows | 10 s after it has taken 30% of the picture |
| phase swirls | every cell is a clock hand pulled towards its neighbours', its colour the way it points. Smooth rainbow curls and spirals that never settle | after 12000 generations |
| generations | Life with an afterglow: a cell that dies fades through several states first. One of eight rules each start: Star Wars (ships and guns), Bloomerang, Fireworks, Faders and others | 10 s after it settles, or after 12000 generations |
| saved image | the stored picture; left out while none is stored | never |

Every start is random, so no two runs are alike. The automata wrap round at the panel's edges
(all but the sandpile, whose grains fall off them).

The last six were added on 2026-11-29. They were tuned from pictures made on the computer and
haven't been tuned on the panel. Their knobs are under Knobs, below.

![The six new patterns](pictures/new-patterns.png)

"Settled" is decided in two ways, and either will do:

1. **The count repeats.** The number of lit cells has repeated, with a period that divides
   60, for 10 seconds (and 120 generations at least). So blinkers and a glider circling the
   panel count as settled.
2. **Nothing new is happening** (since 2026-11-29). A quarter of the cells are watched. Each
   is remembered as it looked when the watch began, and ticked off the first time it looks
   different. A blinker's cells are soon all ticked, whatever its period, and so is a ship's
   track once the ship has been round the panel, and after that they add nothing. The picture
   has settled when, for 10 seconds (and 60 generations), less than 0.2% of the picture has
   been ticked for the first time. That's about 40 cells, and fewer are allowed as more of the
   picture is already ticked.

The second way is for the endings the count misses. Those are a rule that fills the panel and
leaves a still field with blocks blinking in it (the video of 2026-11-29), Sticks with a sixth
of its cells blinking out of step with each other, and Caterpillars and Star Wars down to a
few dots and a ship or two. It looks at what the eye would call a change. For a Life cell
that's whether it's lit (its age doesn't count), and for a forest cell it's whether it's bare,
tree or fire.

- **There are three knobs** for this on the GENERAL page: `settled wait` (the 10 seconds, for
  both ways), `settled change` (the 0.2%; `off` leaves only the count) and `restart after` (the
  12000-generation limit that ends whatever neither way catches).
- **A picture that's lively all over never settles the second way.** Nearly every cell is
  ticked at once, and the watch then begins again from where the picture is.
- **A quiet picture that's still spreading doesn't either,** as long as it spreads faster
  than `settled change` allows. Turn the knob up to end slow ones sooner.
- **The second way isn't used for** Langton's ants, the sandpile and the crystal, which build
  slowly by their nature, for 1-D rules, where every row is new, or for phase swirls, where
  every cell turns for ever. Those have the count and `restart after`, as before.
- **Sparks switch it off for their pattern** (`life sparks`, `brain sparks`, `gen sparks`),
  because they're there to keep a quiet picture going. RPS seeds don't switch it off, because
  its waves keep every cell busy anyway.
- **A quiet stretch can end.** Ships can circle for ten seconds and then collide. Of the 107
  pictures the second way ended in the last trial on the computer, none did anything new in
  the minute that would have followed. An earlier cut of it ended one Star Wars picture half
  a second before such a collision, and the only way to know that is to run the picture on.
- **What it costs:** it looks ten times a second, and once a second while nearly all of the
  picture is changing. A look is a tenth to a quarter of one generation's work (timed on the
  computer and never on the board). At 60 generations a second that's 4% more at the very
  most, and next to nothing for a lively picture.

This was tried on the computer on every pattern, and on Life under 28 other rules:

| Picture | The count alone | With the second way |
|---|---|---|
| ordinary Life (3 runs) | ended at 14, 24 and 29 s | the same, or up to a second sooner |
| Life under B378/S235678, B3/S45678, B37/S1234, which fill the panel (9 runs) | 7 not ended in 100 s | all ended, at 11 to 33 s |
| Generations: Sticks, Caterpillars (6 runs) | none ended in 100 s | all ended, at 15 to 28 s |
| Generations: Star Wars (3 runs) | 2 ended | all 3 ended |
| a forest with no lightning: it fills and stands (3 runs) | ended at 65 to 72 s | ended at 54 to 63 s |
| RPS (with seeds every generation, every 5 s, every 30 s, or none), patchwork, squares, vivid, Brian's Brain, forest, fish & sharks, Fireworks, Bloomerang, Faders, BelZhab, Cooties | not ended in 100 s | not ended |
| spirals (4 runs of 2 minutes) | 1 ended | the same one, within a second of the count |

Which rule the video shows isn't known. Going by its frames, it's a field about four fifths
lit, standing still, with blue blocks blinking in it, and nearly every dark cell has exactly
six lit neighbours. Life under B378/S235678 ends as a still, mostly lit field with blinking
blocks too, so that's what the test uses.

- **Speed:** the **speed** item is generations a second, from 0.1 (one every ten seconds)
  to 10000, and is 60 unless changed. `<` and `>` step it from any page. For an exact value
  select it, type `0.5` or `240` and press Enter. It used to stop at 1 and at 60.
  - **Stopped:** one step below 0.1, or `0` typed. The picture holds. Knobs that only change
    its colours still repaint it, `n` still gives a fresh start, and `>` sets it going
    again from where it was. It's saved like any speed, so a board that starts up still was
    saved that way.
  - **The speed asked for and the speed reached can differ.** The knob pages show both: `asked 240.0 gen/s,
    running 96.3`. When raising the speed no longer raises "running", that pattern is at the
    limit of the processor. Going slower always works.
  - **Which patterns have room above 60 hasn't been measured yet.** At 60, a frame took 25 to
    32 ms for life, RPS and Brian's Brain, 36 for the spirals and 52 for patchwork (the
    second core shows each frame, about 23 ms, while the first works out the next. Before
    it took the showing over those were 38 to 48, 57 to 64 and 80). The lighter patterns
    look to have room, with several generations to a picture, and the spirals and their kinds
    may already be flat out. The status line will show which.
  - **Faster than the processor allows** means faster code or a faster clock. The clock is
    now 200 MHz, a third up (see Build and run). The times above are from 150.
  - **Above 1000** only the cheapest patterns will follow (the ants, 1-D rules), and only
    with `frame gens` raised, since a picture carries that many generations at most (4 as it
    comes).
  - **Plasma, rainbow, fire and sweep** run on a clock that the speed scales. 60 is the pace
    they always had, 120 is twice it and 6 is a tenth of it. They used to ignore the speed.
  - A change from slow to fast takes effect at once, without waiting for the generation that
    was ten seconds off.
- **Tuning anything:** every number that shaped a pattern is now a knob in the menu, with a
  line saying what it does (see Knobs, below). A few are still only in the code. They're
  `LOOKS` in `src/automata.h` (the pairings of colours, reach and neighbours that make
  patterns; most pairings either never get going or only boil), life's starting shapes, the
  ten rules that 1-D rules picks from, and RPS's twelve hand-picked colours.
- **One pattern at every start:** pick it, turn **boot cycle** off, and run **save settings**.
- **Where the count is kept:** in a file, `/starts`, next to the stored picture (it isn't with
  the settings). A reset that lands in the middle of writing it leaves the old count.

This was confirmed on the first board. Twelve restarts in a row, made from the computer
through the bootloader, went through the list in order and back to life. Fast repeated presses
of RESET, and a reset landing during the write of `/starts`, are untried. I've watched the
spirals on the panel. The other automata have only been rendered on the computer.

## Knobs

Every number that shapes a pattern is an item on the GENERAL page or on the pattern's own
page. What they're called here is what the menu calls them, and what the computer calls
them (`tools/knob.py`, below).

- **Changing one:** the same as any item, with the arrows or by typing the value and Enter. A
  knob that says `wanders`, `random` or `picks` is left to the pattern. Give it a number and
  it holds there, and go left from its lowest number (or press `z`) to hand it back to the
  pattern.
- **When it takes effect:** at once, and the picture is painted again right then, however
  slowly the generations are coming. The few that only matter at a fresh start say so, and for
  those you press `n`.
- **Back to where it started:** `z` on the item, or **knobs to default** at the foot of the
  page for all of them (the PANEL page's settings stay as they are).
- **Keeping them:** **save settings**. Knobs are kept by name, in a text file in the board's
  flash (`/knobs`, one `name=value` line for each knob that isn't at its default), so a
  later build that adds or drops knobs still loads the rest.
- **Keeping several:** presets, below.
- **The slide pot** can have any of them (see Slide pots).
- **How far they go:** as far as the code can take them, which is often further than is any
  use (255 colours, a mood that changes once in ten million generations, a sweep that takes
  ten minutes a pixel). The tables give each knob's range, and beside it the part of the range
  a slide pot covers, where that's less.
  - **Nothing here raises the brightness**, with one exception. `gamma` under 1.0 lifts the
    mid-tones, so the panel draws more on average even though full white is no brighter. With
    the supply as it is, leave it above 1.
  - **A few can make the board slow to answer**, because a generation is worked out in one
    go. That happens with 255 `ants` at 20000 `ant steps`, or with `frame gens` and
    `frame work ms` both far up. The keys still arrive, and `z` on the knob puts it back.
  - **Seeds and sparks** (`rps seeds`, `life sparks`, `brain sparks`) go in with every
    generation, which at 60 a second is a lot of them even at 1. Each has a `gap` knob, in
    seconds. With `rps seeds` at 1 and `rps seed gap` at 5 you get one seed every five
    seconds, whatever the speed. `none` is every generation, as before.

### GENERAL

| Knob | Default | Range | Pot's usual travel | What it does |
|---|---|---|---|---|
| `restart after` | 12000 | never, or 1 to 100000000 gens | never, and up to 1000000 | generations before a fresh start |
| `settled wait` | 10 | never, or 1 to 86400 s | never, and up to 3600 | how long a settled picture stays |
| `settled change` | 0.2 | off, or 0.1 to 50.0 % | off, and up to 5.0 | settled too, with less than this of it new |
| `frame gens` | 4 | 1 to 1000 | 1 to 64 | most generations worked out before a picture is shown |
| `frame work ms` | 20 | 1 to 2000 | 1 to 500 | a frame takes on no more generations after this long |
| `tint` | random | random, or 0 to 255 |  | where on the colour wheel a start's colours begin |
| `tint drift` | 0 | -10000 to 10000 | -255 to 255 | the colour wheel turns this far in 256 generations |
| `gamma` | 2.2 | 0.5 to 8.0 | 1.0 to 4.0 | the curve from picture values to LED brightness |
| `animate from` | 500 | 10 to 25000 kbit/s | no | under this data rate the animations hold still |
| `pot sets` | pattern's own | a job, see below | no | which knob the slide pot on GP26 sets |
| `pot range` | usual | usual, whole | no | usual: the handy part of a knob. Whole: all of it, end to end |
| `pot override` | off | off, or 0 to 100 % | no | a pot position from here, taken in place of the pot's |
| `pot slack` | 40 | 0 to 4095 | no | ADC counts (of 4095) the pot must move to count |
| `pot open swing` | 3000 | 1 to 4095 | no | pulled up less pulled down over this: no pot there |
| `pot level top` | 32768 | 256 to 65535 | no | brightness at the pot's top. Mind the supply! |
| `pot speed low` | 1.0 | 0.1 to 10000.0 gen/s | no | speed at the pot's bottom, if it sets speed |
| `pot speed top` | 60.0 | 0.1 to 10000.0 gen/s | no | speed at the pot's top, if it sets speed |
| `split low %` | 45 | 1 to 98 | no | speed + next: under this the pot sets the speed |
| `split high %` | 55 | 2 to 99 | no | speed + next: over this it steps the pattern |
| `split top speed` | 40.0 | 1.0 to 10000.0 gen/s | no | speed + next: the speed just under the mark |
| `split rest ms` | 200 | 0 to 60000 | no | speed + next: it must rest this long to set speed |
| `show slowest s` | 30 | 1 to 86400 | no | speed + next: seconds a pattern just over the high mark |
| `show quickest s` | 2 | 1 to 86400 | no | speed + next: seconds a pattern, at the pot's top |
| `menu timeout` | 20 | stays, or 1 to 3600 s | no | the on-screen menu closes when left this long |
| `menu place` | bottom | bottom, top | no | where on the picture the on-screen menu is drawn |
| `encoder steps` | 4 | 1 to 4 | no | pin changes to a click of the encoder (most: 4) |
| `preset` | 1 | 1 to the free one at the end | no | the one the two below save to and load (the last: a new one) |

`frame gens` and `frame work ms` were the 4 and the 20 ms in the code. They don't matter much
now that the second core shows the pictures, because the first carries on working out
generations while it waits. `gamma` re-encodes the picture, so it shows on a still one too.

### Life

| Knob | Default | Range | Pot's usual travel | What it does |
|---|---|---|---|---|
| `life born` | 3 | any of the counts 0 to 8 |  | a dead cell is born with this many live neighbours |
| `life stays` | 23 | any of the counts 0 to 8 |  | a live cell lives on with this many live neighbours |
| `life start` | any | any, soup, mirrored soup, shapes, glider guns, a line |  | what a fresh start begins from (n: start afresh) |
| `soup %` | 30 | 0 to 100 | 1 to 100 | live cells in a hundred, in a soup start |
| `mirror soup %` | 40 | 0 to 100 | 1 to 100 | live cells in a hundred, in a mirrored soup start |
| `life sparks` (the pot's) | 0 | 0 to 5000 | 0 to 100 | cells switched on at random every generation |
| `life spark gap` | none | none, or 0.1 to 3600.0 s | none, and up to 60.0 | the sparks come only once in this long |
| `white gens` | 2 | 0 to 255 |  | a newborn cell is white for this many generations |
| `hue per gen` | 2 | 0 to 255 | 0 to 32 | an ageing cell moves this far round the colour wheel |
| `hue ages` | 85 | 1 to 255 |  | a cell's colour stops changing at this age |

`life born` and `life stays` are sets of counts, typed as their digits. `3` and `23` are
Conway's Life, `36` and `23` are HighLife, and `3678` and `34678` are Day & Night. With sparks
on, a picture rarely counts as settled (the count seldom repeats, and the second way isn't
used), so it runs to its `restart after`.

### RPS turf war

| Knob | Default | Range | Pot's usual travel | What it does |
|---|---|---|---|---|
| `rps colours` (the pot's) | 3 | 3 to 255 | 3 to 32 | how many colours fight (3: rock, paper, scissors) |
| `rps seeds` | 4 | 0 to 5000 | 0 to 200 | 2 x 2 squares of a random colour put in each generation |
| `rps seed gap` | none | none, or 0.1 to 3600.0 s | none, and up to 60.0 | the seeds go in only once in this long |
| `rps eaten by` | half ring | half ring, or 1 to 254 | 1 to 15 | how many colours ahead of it eat a colour |
| `rps needs` | 3 | 0 to 8 |  | eaters among a cell's 8 neighbours for it to be eaten |
| `rps needs more` | 2 | 0 to 8 |  | ...plus up to this many more, drawn for each cell |

### Spirals and its kinds

Spirals, patchwork, squares, spirals white and vivid spirals are one automaton with its mood
kept differently. These seventeen knobs have a value for each of the five. The page shows
those of the pattern on the panel, and changing one leaves the other four patterns alone.

| Knob | spirals | patchwork | squares | spirals white | vivid spirals | Range | Pot's usual travel | What it does |
|---|---|---|---|---|---|---|---|---|
| `looks allowed` | 0x00FF | 0x00FF | 0x0018 | 0x00FF | 0x00FF | 0x0001 to 0x00FF | no | the looks its mood may take: bit n is look n |
| `white from` | 0 | 150 | 0 | 0 | 150 | 0 to 255 |  | its paleness wanders over this plus 0 to 2 steps |
| `white step` | 60 | 50 | 60 | 110 | 50 | 0 to 255 | 0 to 127 | the size of a step of its paleness |
| `dark from` | 0 | 120 | 0 | 0 | 0 | 0 to 255 |  | its dark bands wander over this plus 0 to 2 steps |
| `dark step` | 100 | 50 | 100 | 100 | 110 | 0 to 255 | 0 to 127 | the size of a step of its dark bands |
| `white bands` | off | on | off | on | on | off, on |  | paleness in two bands of the wheel, not on every colour |
| `maps` | off | on | off | off | off | off, on |  | the mood differs from place to place, as in patchwork |
| `look` | wanders | wanders | wanders | wanders | wanders | wanders, tight diamond, small zigzags, broad diamond, square mazes, big squares, giant bands, speckled, smooth clouds |  | colours, reach and neighbours: diamonds to clouds |
| `colours` | wanders | wanders | wanders | wanders | wanders | wanders, or 2 to 255 | 2 to 32 | how many colours are in the ring, whatever the look |
| `reach` | wanders | wanders | wanders | wanders | wanders | wanders, or 1 to 254 | 1 to 8 | a cell is eaten by colours up to this many ahead |
| `neighbours` | wanders | wanders | wanders | wanders | wanders | wanders, four, eight |  | which of the cells round a cell may eat it |
| `spiral share` | wanders | wanders | wanders | wanders | wanders | wanders, or 0 to 100 % |  | how much of the picture may be spiral |
| `noise size` | wanders | wanders | wanders | wanders | wanders | wanders, no noise, or 1 to 40 | no noise, and up to 6 | one-colour areas 2n+1 across fill with noise |
| `white` | wanders | wanders | wanders | wanders | wanders | wanders, or 0 to 255 |  | how far the white bands go (255: all the way) |
| `dark` | wanders | wanders | wanders | wanders | wanders | wanders, or 0 to 255 |  | how far the dark bands go (255: all the way) |
| `band width` | 64 | by map | 64 | 64 | 16 | by map, or 0 to 255 | 0 to 128 | how far a band reaches (64: to the next band) |
| `heat` (the pot's) | 0 | 0 | 0 | 0 | 0 | 0 to 255 | 0 to 96 | of 256 cells that could move on, this many hesitate |

The first seven are what makes a kind that kind. The last ten hold a part of the mood that
otherwise wanders (`heat` and `band width` never wander, and stay at what they're set to).
`look` takes any of the eight looks, whether or not it's one of the kind's own. `spiral share`
goes past the quarter the wandering keeps to, and at 100 nothing stops the spirals taking the
picture over.

`colours`, `reach` and `neighbours` are a look's three numbers, held one at a time over
whatever look is in force. The eight looks are the pairings known to make patterns (12 to 32
colours, reach 1 or 2). These three get at all the rest, 2 to 255 colours and any reach.

- **Most pairings make nothing.** With too little reach for the colours the noise never gets
  going, and with too much it only boils. This is from runs on the computer (1500 generations
  each, never seen on the panel), with four neighbours:

  | `reach`, as a part of `colours` | What happened |
  |---|---|
  | under a twelfth (96 colours, reach 4) | nothing moves |
  | a twelfth to a fifth (96 with 8 or 16; 255 with 32) | spirals, 10 to 20% of the cells moving in a generation: slower than the looks' 40% |
  | a third and over (96 with 32) | it boils: 70% and more of the cells move every generation |

  With eight neighbours each line starts at about half the reach (96 colours get going at
  reach 4).
- **Hold one alone and the other two go on wandering** through the looks. `colours` at 20
  still moves between reach 1 and 2, and between four neighbours and eight.
- **Under the maps** (patchwork) the rule differs from place to place, and a held `reach` or
  `neighbours` is the same everywhere.
- **A change of `colours` keeps the picture,** because every cell stays where it was on the
  wheel.

These are shared by all five:

| Knob | Default | Range | Pot's usual travel | What it does |
|---|---|---|---|---|
| `swirl score` | 6 | 1 to 255 |  | how steadily a cell must move on to count as spiral |
| `change after` | 200 | 1 to 10000000 gens | 1 to 100000 | the mood changes after this many... |
| `change spread` | 400 | 0 to 10000000 gens | 0 to 100000 | ...plus up to this many more |
| `noise most` | 3 | 1 to 40 | 1 to 6 | a wandering noise size goes from 1 to this |
| `share 1/n from` | 4 | 1 to 1000 | 1 to 64 | a wandering share is one n-th of the picture: n from... |
| `share 1/n to` | 8 | 1 to 1000 | 1 to 64 | ...to this |
| `maps slower` | 3 | 1 to 100 | 1 to 20 | with maps, the mood changes this many times less often |
| `map blob` | 40 | 8 to 2000 px | 8 to 320 | how big the maps' blobs are |
| `map pace` | 1200 | 1 to 10000000 gens | 10 to 100000 | generations for a place to turn into another |
| `map turn` | 6 | 0 to 14 | 4 to 9 | the wheel's turn from place to place: 5 full, 7 a quarter |
| `band thin` | 12 | 1 to 255 | 4 to 128 | the thinnest bands the width map gives |
| `band wide` | 64 | 1 to 255 | 4 to 128 | the widest bands the width map gives |
| `map cut` | 100 | 0 to 255 |  | a map gives no white or dark below this (of 255) |
| `map gain` | 3 | 1 to 255 | 1 to 16 | ...and this steeply more above it |

The maps only do anything in a kind with `maps` on. `map turn` at 5 runs the colours in
gradients that swamp the blocks, and at 7 it's barely there.

### Brian's Brain, Langton ants, 1-D rules

| Knob | Default | Range | Pot's usual travel | What it does |
|---|---|---|---|---|
| `brain fires at` | 2 | any of the counts 0 to 8 |  | a ready cell fires with this many firing neighbours |
| `brain rest` | 1 | 1 to 250 | 1 to 8 | generations a cell rests after it has fired |
| `brain soup %` | 10 | 0 to 100 | 1 to 100 | cells firing in a hundred, at a fresh start |
| `brain sparks` (the pot's) | 0 | 0 to 5000 | 0 to 100 | ready cells set firing at random every generation |
| `brain spark gap` | none | none, or 0.1 to 3600.0 s | none, and up to 60.0 | the sparks come only once in this long |
| `ants` | 2 to 4 | 2 to 4, or 1 to 255 | 2 to 4, and up to 16 | how many ants (2 to 4: drawn afresh at each start) |
| `ant steps` (the pot's) | 40 | 1 to 20000 | 1 to 400 | steps every ant takes in a generation |
| `rule` (the pot's) | picks | picks, or 0 to 255 |  | the rule's number (picks: one of ten good ones) |
| `rule start` | either | either, one cell, random row |  | what the first row is (n: start afresh) |
| `rule screens` | 4 | 1 to 1000000 | 1 to 1000 | screens scrolled before a fresh start |
| `rule hue step` | 1 | 0 to 255 | 0 to 32 | each new row moves this far round the colour wheel |

A `rule` number takes effect at once, on the next row. Odd rule numbers light a dark row.

### Forest fire

| Knob | Default | Range | Pot's usual travel | What it does |
|---|---|---|---|---|
| `forest growth` | 25 | 0 to 10000 | 1 to 200 | of 10000 bare cells, this many sprout each generation |
| `forest lightning` (the pot's) | 4 | 0 to 1000000 | 0 to 100 | of a million trees, this many are struck each gen |
| `forest spread %` | 80 | 0 to 100 |  | a tree catches from each neighbour alight this often |
| `forest sides` | eight | four, eight |  | fire crosses to the four cells beside it, or all eight |

`forest lightning` is the one to play with. Rare strikes let the forest grow thick, and then a
fire takes most of the picture. Frequent ones keep it thin and the fires small. `forest
spread %` at 100 gives clean square fronts. Lower than that they're ragged and smaller (at 30
the most alight at once was 125 cells, against 330 as it comes), and fire still gets through.

### Fish and sharks

| Knob | Default | Range | Pot's usual travel | What it does |
|---|---|---|---|---|
| `fish breed` | 3 | 1 to 120 | 1 to 20 | generations between a fish's young |
| `shark breed` | 9 | 1 to 120 | 1 to 40 | generations between a shark's young |
| `shark starve` (the pot's) | 4 | 1 to 255 | 1 to 16 | generations a shark lasts on one fish |
| `sea fish %` | 30 | 0 to 100 |  | cells in a hundred that start as fish (n: start afresh) |
| `sea sharks %` | 3 | 0 to 100 |  | cells in a hundred that start as sharks |
| `sea restock` | 60 | 0 to 5000 | 0 to 200 | how many arrive when the fish or sharks have died out |

A shark that lasts longer on a fish (`shark starve` up) keeps the fish thinner and gathers
the sharks into thick bands. With the fish as they come, neither kind died out at any `shark
starve` from 1 to 16 in 6000 generations on the computer. With `fish breed` at 40 the sharks
did, once or twice, and `sea restock` put some back. A young shark is born as hungry as its
parent, so sharks can't live by breeding alone.

### Sandpile

| Knob | Default | Range | Pot's usual travel | What it does |
|---|---|---|---|---|
| `sand grains` (the pot's) | 6 | 0 to 1000 | 0 to 24 | grains dropped each generation |
| `sand sweeps` | 3 | 1 to 50 | 1 to 12 | times a generation that every pile of four topples |
| `sand drops` | either | either, the middle, a few places, anywhere |  | where the grains fall (n: start afresh) |
| `sand places` | 2 to 5 | 2 to 5, or 1 to 12 |  | how many places "a few" is |

A place can only topple once a sweep, four grains at a time, so `sand grains` over four times
`sand sweeps` piles up faster than it spreads. The place fills to 250 and the rest is lost.

### Crystal

| Knob | Default | Range | Pot's usual travel | What it does |
|---|---|---|---|---|
| `crystal stick %` (the pot's) | 35 | 1 to 100 |  | a speck touching the crystal joins it this often |
| `crystal walkers` | 1500 | 0 to 4000 |  | specks wandering at once |
| `crystal steps` | 3 | 1 to 50 | 1 to 10 | steps every speck takes in a generation |
| `crystal seeds` | any | any, the middle, a few specks, the floor |  | what it grows from (n: start afresh) |
| `crystal fill %` | 30 | 1 to 100 |  | it stops growing with this much of the picture taken |
| `crystal hue` | 48 | 1 to 1000 | 1 to 100 | cells that join before the colour moves a step |
| `crystal dust` | 30 | unseen, or 1 to 255 |  | how bright the wandering specks are drawn |

`crystal stick %` at 100 gives thin fronds with wide bays, and at 5 it gives a dense blob,
since a speck then mostly bounces off the tips and finds its way inside.

### Phase swirls

| Knob | Default | Range | Pot's usual travel | What it does |
|---|---|---|---|---|
| `phase coupling` | 150 | 0 to 255 |  | how hard a cell is pulled into step with its neighbours |
| `phase lag` (the pot's) | 32 | 0 to 255 | 0 to 40 | ...or to this far behind them: 0 calm, 32 curls, 45 boils |
| `phase turn` | 300 | -5000 to 5000 | -1000 to 1000 | every cell's own pace: 65536ths of a turn a gen |
| `phase spread` | 0 | 0 to 255 | 0 to 60 | how far the cells' own paces differ |
| `phase noise` | 0 | 0 to 1000 | 0 to 100 | a random push to every cell each generation |
| `phase colours` | 1 | 1 to 8 |  | turns of the colour wheel to a turn of the phase |
| `phase dark` | 160 | 0 to 255 |  | how dark the dark band on each turn of colour is |

`phase lag` is the knob that matters most here. At 0 it falls slowly into step, with pinwheels
where every colour meets. Around 20 the picture is worms, 32 curls them into spirals, from about
40 it breaks into blocks, and by 64 it's noise. `phase spread` and `phase noise` roughen any of
these.

### Generations

| Knob | Default | Range | Pot's usual travel | What it does |
|---|---|---|---|---|
| `gen rule` (the pot's) | picks | picks, Star Wars, Bloomerang, Caterpillars, Fireworks, Faders, Sticks, BelZhab, Cooties, own | Star Wars to Cooties | the rule (own: the three knobs below) |
| `gen stays` | 345 | any of the counts 0 to 8 |  | own rule: a live cell stays with this many round it |
| `gen born` | 2 | any of the counts 0 to 8 |  | own rule: a dead cell is born with this many |
| `gen states` | 4 | 2 to 255 | 2 to 32 | own rule: alive, dead, and the fading ones between |
| `gen start` | the rule's | the rule's, soup, a patch, specks |  | what a fresh start begins from (n: start afresh) |
| `gen soup %` | 25 | 0 to 100 |  | live cells in a hundred, in a soup start |
| `gen sparks` | 0 | 0 to 5000 | 0 to 100 | pairs of cells switched on at random every generation |
| `gen spark gap` | none | none, or 0.1 to 3600.0 s | none, and up to 60.0 | the sparks come only once in this long |

The rules, as they're written elsewhere (stays/born/states), are Star Wars 345/2/4, Bloomerang
234/34678/24, Caterpillars 124567/378/4, Fireworks 2/13/21, Faders 2/2/25, Sticks 3456/2/6,
BelZhab 23/23/8, Cooties 23/2/8. `own` runs whatever the three knobs under it say. With
nothing staying, born with 2, and 3 states it's Brian's Brain, and with 23, 3 and 2 states it's
Life. Five more were tried and left out. Frogs, Transers, Banners and Chenille die out
within a few hundred generations on a picture this size, and Lava only creeps.

### Plasma, rainbow, fire, sweep

| Knob | Default | Range | Pot's usual travel | What it does |
|---|---|---|---|---|
| `plasma x` | 3 | -127 to 127 | -16 to 16 | waves across the picture |
| `plasma y` | 4 | -127 to 127 | -16 to 16 | waves down the picture |
| `plasma diagonal` | 2 | -127 to 127 | -16 to 16 | waves along the diagonal |
| `plasma ms/step` | 24 | 1 to 60000 | 1 to 1000 | milliseconds a step of its clock, at speed 60 |
| `plasma colours` (the pot's) | 3 | 1 to 64 | 1 to 16 | less is more turns of the colour wheel |
| `rainbow x` (the pot's) | 2 | -127 to 127 | -16 to 16 | how fast the colours change across the picture |
| `rainbow y` | 2 | -127 to 127 | -16 to 16 | how fast the colours change down the picture |
| `rainbow ms/step` | 12 | 1 to 60000 | 1 to 1000 | milliseconds a step of its clock, at speed 60 |
| `fire ms/step` | 16 | 1 to 10000 | 1 to 1000 | milliseconds a step of the fire, at speed 60 |
| `fire dark` | 96 | 0 to 255 |  | of 256 embers under the picture, this many are dark |
| `fire cooling` (the pot's) | 261 | 256 to 4000 | 256 to 300 | more cools the flames sooner, so they stand lower |
| `sweep x ms` (the pot's) | 25 | 1 to 600000 | 1 to 200 | milliseconds for the upright line to move a pixel |
| `sweep y ms` | 40 | 1 to 600000 | 1 to 10000 | milliseconds for the level line to move a pixel |

### Presets

A preset is a picture, meaning the pattern, the speed, and every knob that shapes a picture, for
all the patterns at once. The board keeps as many as its file system has room for, numbered
from 1. The numbers go one past the last that holds anything, so there's always a free one at
the end, and a save there adds another after it.

- **At the menu:** on GENERAL's second page and at the foot of every pattern's page are
  **preset**, **save preset** and **load preset**. Pick a number on **preset** (it shows what
  that one holds: `3 life`, `12 empty`), then Enter on one of the other two. Left from 1 is
  the free one at the end, or you can type a number. Saving over a preset that holds something
  doesn't ask first, so look at what **preset** shows before you save.
- **A save says what it kept,** once it has read it back: `Preset 12 saved, checked: RPS turf
  war, speed 2.5, 5 knobs changed.` A load says what it brought: `Preset 12 loaded: RPS turf
  war, speed 2.5. Brightness and the pots stay.`
- **What isn't in one:** brightness, gain and the rest of the PANEL page, `gamma`, and
  everything of the pots'. Loading a preset leaves all of those as they are, so a preset
  can't make the panel brighter.
- **The pot is ignored after a load,** the way it is when a knob is typed, so the preset's
  values stay until the slider is moved.
- **A load starts the pattern afresh,** since some knobs only take effect at a start.
- **Where they are:** text files in the board's flash, `/preset1`, `/preset2` and so on, the
  same `name=value` lines as `/knobs` under a `pattern=` and a `speed=` line. They survive a
  firmware upload, and **factory defaults** leaves them. A knob a later build no longer has
  is skipped.
- **The nine there used to be** are still there under their numbers. If some of them were
  never used (2 and 7 kept, say), the numbers go to 8 and the gaps show as `empty`, and they
  can be saved to like any other.
- **How many fit:** the file system is 0.5 MB in 4 KB blocks. A preset over 256 bytes, which
  is about eight knobs off their defaults, takes a block, and a smaller one is kept in the
  directory itself. The firmware won't make a new one when less than 16 KB is free (`No room
  for another preset`), which leaves room for **save settings** every time. One that's already
  there can still be written over. On the computer, in a file system set up as the board's,
  with the stored picture beside them and that rule, 110 of the large kind went in, or 243 of
  250 bytes. That limit hasn't been reached on the board itself.
- **There's no way to delete one yet,** other than saving over it.
- **save settings is a different thing.** It keeps everything, brightness included, as what
  the board starts up with. A preset only comes back when you load it, and saving one doesn't
  change what the board starts up with.

From the computer, with the serial monitor closed:

```bash
python3 tools/knob.py --presets                 # what each holds, and which number is free
python3 tools/knob.py --preset-save 3           # the picture showing, into 3
python3 tools/knob.py --preset-save new         # ...or into the free one at the end
python3 tools/knob.py --preset-load 3
python3 tools/knob.py --export calm.txt         # the picture showing, into a file on the Mac
python3 tools/knob.py --import calm.txt         # show a file's picture
python3 tools/knob.py --import calm.txt --preset-save new
```

`--presets` prints a line each, ending with the free one:

```
1: RPS turf war, speed 2.5
2: generations, speed 30.0
3: free (there is always one more: a save here adds the next)
```

A number past the free one is refused (`There is no preset 5: they go from 1 to 3, the free
one at the end.`), so a slip of the finger can't leave a gap of thousands.

An exported file is a few lines of text, to keep, edit or pass on:

```
pattern=RPS turf war
speed=2.5
rps colours=200
rps seed gap=5.0
```

A line in it that isn't part of a picture (`level=65535`) is refused on import and
reported.

### From the computer

```bash
python3 tools/knob.py
```

lists every item of the menu with its value, range, default and what it does. Close the
serial monitor first. A word after it lists only the lines with that word in them.

```bash
python3 tools/knob.py heat=40 speed=0.5 "pot sets=white" "look=square mazes"
```

sets them, by the names the menu shows and with values written as the menu shows them. Add
`--save` to keep everything for the next start, and it prints what the board says it kept, once
the board has read it back. `"white@patchwork=120"` sets a spirals knob
of a pattern other than the one showing, `afresh` starts the pattern again, `defaults` puts
every knob of the knob pages back, and `controls` says what the encoder's and buttons' pins
read.

On the wire it's byte 0x03, the line, a newline, answered with 0x06 (or 0x15 for a name
or value it doesn't have), which is what `send_video.py` already did for the brightness.

## Pixel patterns and USB video

Every pattern except the chip test draws into a 160 × 135 picture, which the five PANEL
order items place onto the chips. Those orders are guesses until the panel confirms them.
Start with **orientation**. When the orders are right it shows:

- a white border, with a straight diagonal from the top-left corner to the bottom-right;
- corner blocks: red top-left, green top-right, blue bottom-left, white bottom-right;
- an upright yellow F;
- cyan ticks down the left side, one in the top band rising to five in the bottom band;
- a magenta staircase along the top, one pixel long on the left rising to ten on the right.

How to read a wrong picture:

- **Pure colours and clean shapes in the wrong places** (broken diagonal, jumbled
  staircase, swapped corners): an order item needs flipping. If no combination fixes it,
  the panel's order isn't a simple mirror, so note what you see.
- **Muddy or wrong colours everywhere, or noise:** the bits aren't landing, and no order
  item fixes that. Go back to the chip test's colour item and to DCLK edges.

If pictures look dark, raise **level**.

A frame takes its load time (about 10 ms at the default 20000 kbit/s) plus drawing and
encoding, and the status line shows what the last frame took. Raise **data rate** for more, and
note where the picture starts to break. Under 500 kbit/s the animations hold still (the
`animate from` knob).

USB video takes frames from the computer. Close the serial monitor first. This is a moving
test picture, with no video file needed:

```bash
ffmpeg -nostdin -re -f lavfi -i testsrc=size=160x135:rate=30 -f rawvideo -pix_fmt yuvj420p - | python3 tools/send_video.py
```

And this is a video file, cropped to fill the panel:

```bash
ffmpeg -nostdin -re -i clip.mp4 -vf "fps=30,scale=160:135:force_original_aspect_ratio=increase,crop=160:135:exact=1" -f rawvideo -pix_fmt yuvj420p - | python3 tools/send_video.py
```

It needs `ffmpeg` and `pyserial`. Frames travel as YUV 4:2:0 (`yuvj420p`), half the bytes
of RGB, because USB is the slow link, and only the rows that changed since the last frame
are sent. The second core converts, encodes and loads each frame while the next one
arrives, and it redoes only the rows that changed.

No frame may cost more than `--budget` bytes (default 17000). When more than that has
changed, the rows that have waited longest go first and the rest follow in the next frame,
so a picture that's moving everywhere is refreshed in two interleaved halves, like
interlaced TV, at twice the frame rate. Once it stops moving the panel catches up and holds
exactly the picture sent. `--budget 0` sends every changed row every time.

Measured on the first panel:

| Picture | Frames a second | What limits it |
|---|---|---|
| Everything moving | about 30, in interleaved halves | USB: half a frame takes 31 ms to arrive |
| Everything moving, `--budget 0` | about 16, every frame whole | USB: a whole frame takes 60 ms |
| A small part moving, like a cursor | about 60 | The 60-a-second test source; the panel side took 16 ms |
| Still | nothing is sent | |

While the sender runs, `+` and `-` change the panel's brightness (the menu's **level**),
and the new value is saved in the panel when the sender stops. It offers the newest frame
each time and drops the rest. When it stops it prints where the last frame's time went and
checks, by checksum, that the panel holds exactly what was sent.

`known-good/firmware-video.uf2` is the build these figures were measured on, and
`known-good/firmware-menu.uf2` is the menu build from before pixel patterns and video (neither is in this repo
yet).

## Start-up picture

```bash
tools/boot_image.sh picture.png
```

This crops the picture to fill 160 × 135, stores it in the panel's flash, and makes it the
saved pattern ("saved image"). It replaces whatever picture was stored before. Close the
serial monitor first.

With **boot cycle** on, the picture is one stop in the cycle, after rainbow. To see it at
every start, turn **boot cycle** off and run **save settings** while it's showing. The
picture stays stored either way and can be chosen as the "saved image" pattern.

On the very first use the board dropped off USB once while storing. It has worked every time
since, including straight after a restart, and the cause was never found. If it happens, run
the command again.

## On-screen menu

This is for running the panel with no computer beside it. It's a menu drawn on the panel
itself, over the picture, worked by a rotary encoder and a button or two. I haven't wired the
encoder and buttons yet, so this has only been drawn and worked on the computer. Until they're
wired, four keys in the terminal stand in for them.

![The on-screen menu](pictures/menu.png)

### What the controls do

| The menu is | Turning the encoder | Pushing it | Back button |
|---|---|---|---|
| closed | the next or the last show pattern; its name shows for two seconds | opens the menu | nothing |
| open | down and up the list, which goes round | takes hold of the item; on an action (**save preset**, **start afresh**), does it | closes the menu |
| open, an item held | changes the item; spun fast, a long run of numbers goes by faster | lets go | lets go |

- **Push and hold** (0.7 s) closes the menu from anywhere. So does holding the back button.
- **Left alone** for 20 seconds it closes itself (`menu timeout`; `stays` keeps it up).
- **A second encoder**, if there's one, changes the selected item without it being held, and
  its push puts the item back to its default (but never the level).
- **The next button** is the next show pattern, as Space is in the terminal.

### What is on it

The list is the pattern's own page and the GENERAL page of the terminal's menu, run together:
**pattern**, **level** and **speed**; the knobs of the pattern showing; the general knobs;
then **start afresh**, **knobs to default**, the presets and **save settings**. The title
says which group the selected item is in and where in the list it is (`KIND 5/65`).

- **The PANEL page isn't on it.** Timing, config registers, pins and the chip test are for
  the terminal. The current gain isn't on it either.
- **Brightness by hand stops at `pot level top`** (32768, half of full), the way a pot on
  brightness does. A click is a quarter up or a fifth down, with no speeding up. A level set
  higher from the terminal can come down from the controls and can't go back up from them.
- **The pattern item** goes through every pattern except the chip test and USB video. (The chip
  test addresses chips instead of pixels, so there's no picture to draw a menu over.) While
  either of those shows, pushing does nothing and turning leaves for the first show pattern.
- **It covers the bottom 39 rows** of the picture while it's open (`menu place`: or the top),
  and the rest goes on running, so you can see a knob's effect as you turn it.
- **The terminal follows along.** With someone at the terminal's menu, its page shows what the
  controls change. And the pot, as with any knob set from elsewhere, is ignored until it's
  moved.
- **`tools/grab.py`** reads the picture back with the menu in it, as the panel shows it.

### Wiring the controls

Every control is a switch from its pin to ground. The pins' own pull-ups are on, so there are
no resistors to fit, and a control that isn't wired does nothing.

| Control | Pin | Goes to |
|---|---|---|
| encoder, A and B | GP14, GP15 | the encoder's two outer pins of three; its middle (common) pin to GND |
| encoder push | GP16 | one side of its switch; the other side to GND |
| back button | GP17 | the button; its other side to GND |
| next button | GP18 | the button; its other side to GND |
| second encoder, A and B (optional) | GP19, GP20 | as the first |
| second encoder push | GP21 | as the first |

- **Only 3.3 V.** A bare encoder needs no supply at all. A breakout board with a `+` pin (the
  common KY-040) has pull-up resistors to that pin, so leave it unconnected or give it 3V3.
  Never give it 5 V.
- **It turns the wrong way:** swap A and B.
- **It takes two clicks to move one step, or one click moves two:** that's the `encoder steps`
  item. Most encoders change their pins four times a click (4, as it comes), some change them
  twice and a few once.
- **Checking the wiring:** `python3 tools/knob.py controls` says what every one of those pins
  reads now (high: open; low: closed to ground) and how many clicks and presses have been
  seen since the start. A pin that reads low with nothing pressed is shorted or on the wrong
  terminal.
- **The second encoder shares GP20 and GP21 with the eight-pot switch's address lines,** so
  with `POT_SWITCH` on it's left out.
- The pins are in `src/main.cpp` (`PIN_ENC_A` and its neighbours), if other pins suit you
  better.

### In the terminal, until the controls are there

| Key | Stands in for |
|---|---|
| `j`, `k` | the encoder, a click down the list (or up in value) and a click back |
| `J`, `K` | ten clicks |
| `l` | its push |
| `L` | push and hold |
| `h` | the back button |
| `u`, `i`, `o` | the second encoder: a click back, a click on, its push |

The firmware can also be run on the computer with these keys (Build and run, `sim_port`),
though that only shows the terminal's page and you don't see the panel.

### Its knobs, and its letters

`menu timeout`, `menu place` and `encoder steps` are on the GENERAL page (the SCREEN group) and
are saved by **save settings**. No preset holds them.

The letters were drawn for this. They're 5 dots wide and 7 high, with an eighth row for the
tails of g, j, p, q and y, and 26 fit on a line. They're in
`tools/make_font.py` as pictures of dots, so change one there and run it to write
`src/osd_font.h`.

### What has not been tried

Everything that needs the hardware:

- **Real contacts.** The pins are read a thousand times a second by a timer. A press must be
  steady for 8 ms to count and a hold is 0.7 s. Those numbers and the fast-spin steps come
  from sums and from a pretend encoder, and none of them has been tried with one on the bench.
- **The timer beside the panel's own timing.** It's a few microseconds a millisecond. It
  shouldn't show, and it hasn't been looked for.
- **How it reads on the panel** at the brightness in use. The letters are drawn at full white
  and a dimmer grey, before gamma, so at a low level the grey rows may be faint.

## Slide pots

A slide pot can be given any knob of the knob pages, the brightness or the speed. With no pot
wired nothing changes, and every pattern runs exactly as it would without this. I've tried one
pot. The eight-pot wiring hasn't been tried.

### One pot (how the firmware is built now)

| Pot | Goes to |
|---|---|
| one end | 3V3 |
| other end | GND |
| wiper (the pot's middle terminal) | GP26 |

Use the board's own 3V3 and never the panel's supply or VBUS, because the ADC pin takes 3.3 V
at most.

GP26 is also the continuity meter's probe A, so take the pot off to use the meter.

Get the terminals right before powering it. The two ends of the track go to 3V3 and GND and
the wiper goes to GP26. If the wiper ends up on GND or 3V3, sliding to one end shorts the 3V3
rail to ground. The readout shows it. A pot that reads 0% (or 100%) wherever the slider is,
while the `swing` number changes as it moves, has an end and the wiper swapped, or one end
not connected.

What the pot sets is the **pot sets** item on the GENERAL page. As it comes, that's
`pattern's own`. Each pattern has one knob marked as its own, and the pot gets that one while
the pattern shows.

| Pattern showing | The pot sets | Bottom to top of its travel |
|---|---|---|
| spirals and its kinds | `heat` | 0 to 96. At the bottom the rule is exact. Sliding up, more of the cells that could move on a colour hesitate: a little turns the tight diamond spirals into broad ragged bands, a third of the way gives big round spirals, and the top melts them into wide soft waves |
| RPS turf war | `rps colours` | 3 to 32 colours (the knob goes to 255) |
| life | `life sparks` | 0 to 100 cells switched on at random each generation |
| Brian's Brain | `brain sparks` | 0 to 100 |
| Langton ants | `ant steps` | 1 to 400 steps a generation |
| 1-D rules | `rule` | rule 0 to rule 255 |
| plasma | `plasma colours` | 1 to 16 |
| rainbow | `rainbow x` | −16 to 16 |
| fire | `fire cooling` | 256 to 300 |
| sweep | `sweep x ms` | 1 to 200 |
| forest fire | `forest lightning` | 0 to 100 strikes a million trees |
| fish & sharks | `shark starve` | 1 to 16 generations |
| sandpile | `sand grains` | 0 to 24 a generation |
| crystal | `crystal stick %` | 1 to 100 |
| phase swirls | `phase lag` | 0 to 40: calm, worms, spirals, and the start of the boil |
| generations | `gen rule` | the eight rules, Star Wars to Cooties |
| the others | nothing | |

Heat in the spirals and the colours in RPS are what the pot did before. The rest is new and
untried on the panel.

**How much of a knob the pot covers** is the **pot range** item, on the GENERAL page.

- **usual** (as it comes): the handy part. Most knobs go much further than is any use on a
  slider, so the pot covers the part worth sliding through. For the knobs that were widened
  on 2026-11-29, that's the range they had before. The knob tables give it for each knob.
- **whole:** all of it, end to end. A range that runs to thousands or millions is then
  covered in equal ratios (1, 10, 100, 1000 each get the same share of the travel), with the
  lowest fiftieth of the travel at the knob's lowest value, which is often `never` or `none`.
- A pot never lands on `wanders`, `random` or `picks`. It always gives a number.
- Changing **pot range** moves nothing until the pot is next moved.

**pot sets** can instead be any knob by name (go left and right through them, or type its
number), or one of these:

| pot sets | What the pot does |
|---|---|
| `nothing` | nothing |
| `brightness` | the **level**, 256 at the bottom doubling evenly to `pot level top` (32768, half of full) |
| `speed` | the **speed**, from `pot speed low` to `pot speed top` (1 to 60), in equal ratios |
| `speed + next` | speed in its lower half; pushed into its upper half, the next pattern, and again and again while it stays there (every 30 s just above the middle down to every 2 s at the top). The six `split` and `show` knobs are its numbers |

A knob set by name only does anything while a pattern that uses it is showing. A knob the
pot leaves keeps the value the pot gave it. Press `z` on it to let it wander again.

**The terminal shows what the pot is doing**, on the knob pages' second status line and in
the green line of the PANEL page, and the page follows as you slide:

```
 Pot GP26 43% (swing 120): sets heat = 41 (0 to 96).
 heat: of 256 cells that could move on, this many hesitate
```

or `No pot found on GP26 (swing 3805). It would set heat.`, or that the pattern showing doesn't
use the knob it's on.

**Overriding it from the terminal.** There are two ways.

- **Set the knob itself:** select `heat`, or whatever the pot is on, and change it with the
  arrows or type a value, or from the computer run `python3 tools/knob.py heat=60`. The value
  stays, and the pot is ignored (the page says `heat was set here. The pot waits until it moves.`)
  until you slide it again. Then the pot sets the knob again, from wherever it then stands.
  `+`, `-`, `<` and `>` do the same when the pot is on brightness or speed.
- **Stand in for the pot:** `pot override` on the GENERAL page is a pot position in percent,
  taken in place of the real one, whether or not a pot is wired. So everything the pot can do
  can be done with no pot: `python3 tools/knob.py "pot override=50"`. `off` goes back to
  the real pot.

The pot's job is saved with the other knobs by **save settings**. The job the build before
this one kept (its `pot=n` number) is taken over the first time, so 8, heat, becomes
`pattern's own`, which is what 8 did. `pot=n` and `pot=name` from the computer still work.

Two things changed from that build. With the pot on some other knob, RPS no longer takes its
colours from the slider anyway. And a pot on `look` now goes through all eight looks, where
before it only went through the ones the kind allows.

I tried it on the first board with a pot of about 10 k, in the build before, and the reading
follows the slider from 0 to 100%. This build's pot code has only run on the computer.

The port's name changes with the USB socket the board is in, and `ls /dev/cu.usbmodem*` shows
it.

The board's LED blinks once a second while the firmware's main loop is running. Twice on
2026-11-28 the board was on USB but answering nothing after I'd unplugged it and plugged it
in again, and a press of RESET brought it back. The cause wasn't found. If it happens again,
look at the LED. Blinking means the firmware is running and only the serial link is dead.

### Eight pots (set `POT_SWITCH` to true in `src/main.cpp`)

The pots go through one CD4051 (8-way analog switch), on the board's own 3V3.

| CD4051 pin | Goes to |
|---|---|
| 16 (VDD) | 3V3 |
| 8 (VSS), 7 (VEE), 6 (INH) | GND |
| 3 (common) | GP26 |
| 11 (A), 10 (B), 9 (C) | GP20, GP21, GP22 |
| 13, 14, 15, 12, 1, 5, 2, 4 | the wipers of pots 0 to 7 |

Each pot has one end on 3V3, the other on GND, and its wiper on a channel. Leave unused
channels open. This is the pinout of the Testolomew control board with the address lines
moved (GP0, GP1 and GP3 drive the panel here), so that board works too, with its controls
landing on whichever knobs their channels are.

The eight channels start as brightness, speed, look, spiral share, noise size, white, dark,
band width. `pot3=heat` from the computer gives channel 3 another job (only the first
channel's job is in the menu, and only that one is saved). The terminal shows where all
eight stand.

### Notes

- **How it tells a pot from nothing:** it pulls GP26 up and then down with the chip's own
  resistors. An open pin follows them from rail to rail and a pot holds it. The dividing
  line is the `pot open swing` knob, 3000, which comes from sums and has never been measured.
  The terminal shows the swing it last read.
- **Jitter:** a reading must move by more than `pot slack` (40 of 4095) to count.
- **Pot value:** 10 k is ideal. The 250 k slide pots should read as present by those sums.
  They're a high resistance for this ADC though, so check one at both ends and the middle, and
  if it reads off or jitters, put 100 nF from its wiper to ground or use lower-value pots.
- **Brightness top:** a pot on brightness stops at half of full (`pot level top`), because
  I've never measured what the panel draws at full white. If you raise it, keep the supply's
  current in view. The menu's **level** still goes to 65535.

## When the panel is dark: the board as a meter

There are two ways to measure without a meter. Both read 0 to 3300 mV on an ADC pin, and neither
drives the panel. **Never put more than 3.3 V on an ADC pin.** For the panel's supply, put
two equal resistors in series from its plus to ground, the pin on their join, and double
the reading.

- **The voltmeter firmware,** in `voltmeter/` (also not in this repo yet). It prints GP26, GP27 and GP28 four times a
  second, in millivolts and doubled, and prints `open` for a pin with nothing on it (a
  floating pin otherwise shows about 750 mV, which looks like a reading). Load it with
  `pio run -t upload` in that folder, or drag `voltmeter/voltmeter.uf2` onto the board in
  BOOT mode, and watch it in any serial terminal. `pio run -t upload` in the repo's top folder puts
  the panel firmware back.
- **Parked mode** of the panel firmware: send `park` from the computer (byte 0x03, `park`,
  newline). The signals stop and the fourteen panel pins become inputs until the board is
  reset. Then the key `t` drives each panel pin high and low and reads it back, and `v`
  prints the voltage on GP27.

On 2026-11-29, after a night at level 32768 with the gain high, the panel went dark with
scraps of garbage. The Nov 14 firmware showed the same, all fourteen pins tested good, the
grounds were joined (8 to 10 mV between them), and the panel's supply read about 2.4 V with
the panel connected, against the 4.2 V it needs.

## Reading the picture back

```bash
python3 tools/grab.py out.png
```

This asks the panel for its framebuffer over USB and saves it as a PNG, four screen pixels
to a panel pixel. Close the serial monitor first. `--frames 6 --every 2` takes six pictures
two seconds apart and puts them side by side.

It's the picture before brightness and gamma, so it shows what's drawn and tells you nothing
about how bright or what colour the LEDs make it. The chip test isn't drawn in the framebuffer,
so it doesn't show up.

## The panel as a Mac monitor

```bash
tools/monitor.sh
```

This gives macOS an extra display called "Hubba", captures it, and streams it to the panel
through the same USB video path. Close the serial monitor first. It runs until Ctrl-C, which
removes the display again. The first run makes macOS ask to let your terminal record the
screen.

The desktop is 800 × 675 by default and is shrunk 5:1 onto the panel, so windows fit and
text is too small to read. That's the smallest size System Settings > Displays will list.
Anything under about 800 × 600 still works as a display and is hidden there. In Settings
the display is called "Hubba". Use Arrange to place it, and pick one of the larger sizes if
you want more room.

`tools/monitor.sh 1` gives a true 160 × 135 desktop instead (not listed in Settings, and
placed to the left of the built-in screen, level with its top). The second argument is the
frames a second captured (default 30; 60 is untried with a real screen capture), and
anything after that goes to the sender, for example `tools/monitor.sh 5 30 --budget 0`.

Only one "Hubba" display can exist at a time, so a second copy of the script is refused.

The virtual display uses private macOS classes, so a system update can break it. Creating
the display, at both sizes, is tested on macOS 27.2, and I've seen a captured desktop on the
panel.

Until you arrange it, macOS puts the new display to the left of the built-in screen, so move
the pointer off the left edge to reach it. It has its own desktop Space, which starts out
showing only the wallpaper.

## NTSC through a USB capture stick

A capture stick that macOS lists as a camera can feed the panel the same way. Find its
number:

```bash
ffmpeg -hide_banner -f avfoundation -list_devices true -i ""
```

Then, with that number in place of `N`:

```bash
ffmpeg -nostdin -f avfoundation -framerate 30 -i "N:none" -vf "fps=30,scale=180:135,crop=160:135:exact=1" -f rawvideo -pix_fmt yuvj420p - | python3 tools/send_video.py
```

The filter treats the picture as 4:3 and crops the sides to fill the panel. I haven't tried
it with a real stick.

## What we need to learn

| Question | Answer |
|---|---|
| J1 polarity, single rail? | |
| Are the two rows of FPC tails the same pins? | |
| What CTRL does (which level, or floating, lights the panel) | Low gives the right picture. High all but puts the blue out: white turns yellow, cyan green, magenta red (seen 2026-12-11 on the PocketBeagle 2 build). Floating lit the panel on the RP2350 only because the line happened to sit low. On the PocketBeagle it drifted, and the picture came and went. |
| DCLK edges that work (both, or rising only) | Both. The pixel patterns come out right, so the bits land. |
| DATA1–5 → which band, top to bottom | DATA1 is the top band, DATA5 the bottom (band order "1 at top"). |
| Row address 0 and 26 → which row in a band | Scan row 0 is the bottom row of a band (row order "0 at bottom"). Not checked against the frozen row address. |
| Chip 0 → left or right end | Right end (chip order "0 at right"). |
| Channel 0 → left or right within a chip | Right (output order "0 at right"). |
| Colour order | RGB. |
| Highest GCLK and data rate that stay clean | Not explored. The correctly oriented picture ran at GCLK 25000 kHz, 20000 kbit/s and 16 grey bits, which are now the boot defaults. |
| Supply current at level 4096, current gain low | |
