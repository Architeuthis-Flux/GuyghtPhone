# Roadmap: one board instead of a nest of wires

<img src="../media/inside.jpg" width="420" alt="The inside of the case: a computer board, a battery wrapped in tape, and wires everywhere">

*This is why I want a circuit board.*

The first unit is a panel with a computer, sixteen sensor boards, a relay board, a power bank board and about
two hundred hand-soldered wires on its back. It works, and I wouldn't want to build it that way twice. This page
is where I'd take it next. **None of this is designed, drawn or ordered yet.** I'm writing the direction down so
whoever builds a second one knows what would be worth making.

## The idea

One PCB the size of the panel that carries everything the wires carry now:

- **A socket for the PocketBeagle 2**, both headers, so the computer plugs in and can come back out.
- **The panel's connector** on an FFC, in place of twenty ribbon wires. The panel side is an FPC-26 at 1 mm
  (signals on the odd tails, ground on the even ones from 10 to 24, CTRL on 26); see
  [build-hardware.md](build-hardware.md).
- **Battery management**: the cell, charging from USB-C, a fuel gauge the software can read (right now nothing
  on the device can tell that it's charging), and the cutoff switch somewhere a finger can reach it.
- **The panel's supply switch** (a P-MOSFET with a slow start: [mosfet-switch.html](../Beagle/mosfet-switch.html))
  and the clickers' drivers, as parts on the board rather than boards on wires.
- **The magnetometers**, either on the board itself or as tiles (below).
- **Headers for the controls**: drum, trackball, two buttons, tilt sensor, and the brightness knob (a
  potentiometer that pops out of the case when you push it, and hides again when you push it back in).
- **A second panel connector** for the common HUB75 kind of LED panel, so the same board, wand and desktop
  work for people who don't have this particular surplus panel. The software side is a second "link" beside
  [board/link.h](../Beagle/board/link.h): HUB75 panels have no frame memory, so the PRU would refresh them
  itself.

## Magnetometer tiles

Separately from this device, I have a design for small square boards that tile into a sensor array of any
size, for anything that wants a tracked magnet pointer (this device, Jumperless V6, something else). So far it's
a written design with firmware logic that runs on a computer, and no board is drawn.

| | |
|---|---|
| Tile | 40.64 x 40.64 mm, four layers, four sensor sites at 20.32 mm pitch |
| Sensors | each site takes either part: MMC5603NJ fitted, TMAG5273 footprint left empty |
| On each tile | its own microcontroller (a CH32V305 was picked), which reads its four sensors |
| Between tiles | no shared I2C bus: each edge has 3.3 V, ground, a shared trigger and a serial pair |
| Addressing | none to set: each tile announces itself, the one the host is on becomes the root, and positions spread from there |
| To the host | any free edge: 3.3 V, ground, two serial lines; the host receives a finished position |
| Supplied as | a 3 x 3 break-apart sheet (121.92 mm, 36 sensors) |

Here's why it suits this device. The sixteen TMAG5273s on it now use up seventeen GPIO lines and a whole
processor core, and their I2C trick (one clock, a data line each) doesn't scale. Four tiles across fit the panel
board's 163.5 mm height. A host with LEDs wants the sensors read in its dark time, which is what the shared
trigger line is for. A lone tile can imitate the frames Hubba's fit already reads.

I still have to work out how loose tiles join (a row of plated holes, or a sprung interlocking edge) and whether
tiles should be hexagons with an LED each, and I want the position fit timed on the real microcontroller before
any board is ordered.

## Smaller things, in the order they would help

1. A make target that installs everything [build-software.md](build-software.md) lists by hand, shutdown hook
   included.
2. Charger detection, so the top line can say "charging".
3. The draw while asleep, measured and lowered.
4. The case as a documented assembly: named parts, print settings, the order things go in.
5. Pausing an app while its help page is open.
