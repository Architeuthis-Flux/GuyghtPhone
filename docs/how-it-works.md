# How it works

For the curious. You do not need any of this to use the thing or even to build it, but it is the fun part. The
numbers here come from the long references beside the code ([Beagle/README.md](../Beagle/README.md),
[Beagle/desk/README.md](../Beagle/desk/README.md)); where those say something was never measured or never
tried, this page says so too.

## The short version

```
 the wand's magnet
       |
 16 Hall sensors behind the screen ---> the fit: where is the magnet? (100 times a second)
                                             |                    |
                                the pointer and its taps     the light under the tip
                                             |                    |
 apps draw on a screen nobody sees --------> Hubba puts the picture and the light on the LEDs
                                             |
                                    two relays go click
```

One small computer, a PocketBeagle 2, does all of it. Its four ordinary cores run Linux, the desktop and the
maths. Its two small real-time cores (the PRUs) do nothing but clock bits into the panel.

## The panel

<img src="../media/first-light.jpg" width="420" alt="The LED panel lit edge to edge with a swirling coloured pattern, propped on a cardboard box on a workbench">

*The panel showing one of its own patterns, before it had a case.*

The screen is a 160 x 135 LED module at 1.25 mm pitch, the kind made to be tiled into video walls. Here it
stands on its side and is used as 135 across by 160 down. On its back are 50 driver chips (MBI5353), each
looking after 48 LED channels and each with a memory of the frame it is showing. The chips are arranged in five
bands of 27 rows, and each band has its own data line.

So to show a picture you clock five streams of bits into five chains of chips at once, and keep a fast clock
running that the chips use to dim their LEDs.

- **One PRU writes the five data lines and their clock** as one byte at a time, at 19.2 Mbit/s.
- **The other PRU runs the dimming clock** (25 MHz) and the row address.
- **A frame is 207,360 symbols.** At that rate the panel showed 79 frames a second with one of the patterns,
  measured on 2026-12-11. The desktop sends a picture only when something changed, about 80 a second at the
  most, and Settings, Panel, Frames holds it lower if you want the computer's time for something else: a
  picture is about 12 ms of one core.

Two things about this panel are worth knowing before you copy anything:

- **What it draws at full white was never measured.** One night at a high level left a panel dark for good, and
  on the battery a bright full picture sags the cells and restarts the computer. Everything built in keeps most
  pixels dark. [The hardware guide](build-hardware.md) has the rules.
- **One line, CTRL, has to be held low.** High takes the blue out of the picture; left alone it drifts.

More than you want to know: [the microcontroller build](rp2350-build.md), which is where the panel's own
behaviour was worked out.

## The wand

<img src="../media/back-sensors.jpg" width="480" alt="The back of the panel: a small computer board in the middle and many hand-soldered wires going out to small sensor boards on a grid of holes">

*The back of the panel. The small boards on the grid are the sensors; the wires are why there is a
[roadmap](roadmap.md).*

The pointer is a magnet on a stick. Behind the LEDs sit sixteen Hall sensors (TMAG5273), in two rows of eight.
Each one reports the magnetic field at its own spot, in three directions.

1. **Read.** A hundred times a second the computer reads all sixteen. They share one clock wire and have a data
   wire each, so one transaction of 72 clock pulses reads the lot. (The bus is made by hand on seventeen plain
   pins, at 50 kHz.)
2. **Fit.** A magnet makes a particular pattern of field over sixteen places, and only one position and tilt
   of the magnet explains a given pattern. The fit finds it: where the magnet is across the screen, how high
   above it, and which way the stick leans. Timed early on with made-up readings, a fit took 0.15 to 0.35 ms
   as a rule on this board. The fitting code is shared with [Testolomew](https://github.com/Architeuthis-Flux/Testolomew).
3. **Point.** The place across the screen is the pointer. The height is the button: nearer the sensors than
   the touch height and the button is down, and it stays down while the tip slides, so things drag. The touch
   height is 12 mm from the sensors as it comes, which the notes call a guess until measured; Settings,
   Magnets, "Touch = here" and Calibrate measure the real glass.
4. **Glow.** Where the wand is, the panel shows a spot of light in place of an arrow. Its colour is the wand's
   height over the glass by default, it widens to a comet when the wand moves, and a ring spreads from it when
   the wand lands.

![The wand's light alone on a dark screen: a coloured spot follows the tip, stretches when it moves fast, and rings where it touches](../media/screens/light.gif)

*The light, simulated. This and the other films on this page are not footage: the device's own tracking and
light code is fed a made-up magnet, the device's own desktop is filmed off-screen, and the result is shown as
LEDs with the wand drawn in. The gap between the drawn stick's tip and its light is how high it is held; tip on
the light is a touch. [How the films are made](#how-the-films-on-these-pages-are-made) is at the end.*

![Filmed close enough to count the LEDs: a brass wand's tip moves over the dark panel and a soft patch of coloured light follows under it, trailing and changing colour](../media/filmed/glow-close.gif)

*And the light for real, filmed close on the one device: this one is footage.*

You can watch the sensors work on the device itself: System, Diagnostics, the Magnets page.

![Diagnostics, its Magnets page: sixteen cells, one a sensor, fill and change colour as the wand passes over them, with the fit's numbers under them](../media/screens/diagnostics.gif)

<img src="../media/photos/diagnostics-magnets.jpg" width="420" alt="The Magnets page on the real panel: two rows of eight cells with coloured bars, and under them 16 of 16 answer, fit 16/16 97 rounds/s, at 55.5 -47.7 13.8 mm, misfit 3%, pixel 105,137 touching. The wand touches the glass at the bottom right">

*The same page photographed on the device: all sixteen sensors answering, the fit at 97 rounds a second, and the
wand found touching the glass at pixel 105, 137, which is where its tip is in the photo.*

Things that follow from "it is a magnet":

- **Every start measures the sensors with no magnet near,** and calls that zero. So you start it with the wand
  in its holder or well away.
- **The sensors feel the wand a little even in its holder.** There is no sensor in the holder: Settings,
  Magnets, "Probe holder" teaches the panel what the holder looks like, and from then on the wand resting there
  is used to take a fresh zero.
- **Steel tools and other magnets confuse it** while they are near.
- **The trackball's switches are Hall switches too.** They feel the wand's magnet going by, so the ball's steps
  are not counted while the wand is moving near.
- **It is not cheap in pins:** this spends seventeen pins and a processor core on the pointer. The
  [roadmap](roadmap.md) has the plan that replaces it.

The wand is also a first look at how Jumperless V6 will track its probe.

## guyghtOS

The desktop is less exotic than it looks. It is an ordinary X server, the thing Linux programs have drawn
windows on for decades, except that this one has no screen of its own: it keeps its picture, 135 x 160, in a
file.

```
 the wand's place, many times a second          apps: ordinary X programs
              |                                        |
          deskd.py  -- pointer, taps, keys -->  an X screen nobody sees
              ^                                        |  (a file: 135 x 160 pixels)
              |                                        v
            Hubba  <-----------------------------  reads the file,
        (reads the sensors,                        lays the wand's light over it,
         fits the magnet)                          dims it, sends it to the LEDs
```

- **Hubba** is the C++ program that owns the hardware: it drives the panel, reads the sensors and fits the
  wand, reads the controls and plays the clicks. While the file `/run/hubba/desk` exists it shows whatever the
  X screen holds; otherwise it shows its own patterns.
- **deskd.py** is the desktop: it turns the wand's place into an X pointer, a low enough height into a button
  press, the drum into a scroll wheel, A and B into Return and Escape. It also draws the first list.
- **The apps** are plain X programs: Python for most, C++ for Sand, Circuit and Semi. Anything that draws in an
  X window 135 pixels wide runs here.
- **They talk through small text files** in `/run/hubba`: where the wand is, what every control reads, which
  way is down. Commands go in as lines appended to one file. [Adding to it](developing.md) has the list.

Most of the built-in apps are lists, on purpose: the wand is not precise. Its place jitters by a pixel or two
and it slides a little as it lands, so nothing changes where the pointer merely is. A row acts on a tap, a
press and its release on the same row.

<img src="../media/inside.jpg" width="420" alt="The inside of the case: a computer board, a battery wrapped in tape, and wires everywhere">

*Where all of that lives.*

## The clicks

The haptics are two small 3 V relays, a firm one and a softer one. They are only there for the sound and the
kick of the armature. Each is also wired to an LED nood (blue on the soft relay, pink on the main one) that
flashes when it clicks, so a click can be seen as well as felt.

- A click is a short pulse through a relay's coil: a few milliseconds in, and for some clicks out and in again.
  No click holds a coil longer than 60 ms.
- "Soft" and "Softer" are the same second relay let go sooner: 12 ms and 3 ms a pulse as it comes. Softer at
  3 ms was chosen by ear; Soft at 12 ms had not been heard when the notes were written, and both will change as
  the cell runs down.
- Settings, Clicks picks which you feel for each kind of click: A, B, the drum's turn and its push, the ball's
  roll and its press, the wand's tap, and whatever an app asks for.
- A coil wants about 120 mA, far more than a pin gives, so each relay has a transistor of its own. (The 120 mA
  is a datasheet figure from memory, not a measurement.)
- Any program can ask for one: `echo "click tap" >> /run/hubba/say`.

## Power, briefly

One cell. The computer runs straight from it; a power bank board is there only to charge it. A transistor
switch turns the panel's supply on slowly, because a panel that is powered with nothing driving it draws a lot
of current, and a relay in that place pulled the supply low enough to restart the computer. The whole story,
with what was never measured, is in [the hardware guide](build-hardware.md#6-power).

## How the films on these pages are made

There is exactly one Guyght Phone, and until 2026-12-29 there was no good footage of its screen in use, so most
films of the screen in these pages are simulations. (The ones marked *filmed* are footage; they are together in
[the real one](photos.md).) The simulations are made from the device's own code, which is the interesting part:
nothing in them is drawn by hand except the stick.

1. **A scene is a few lines of Python:** the wand comes in, goes somewhere, taps, draws, leaves. That becomes a
   path: the tip's place and height sixty times a second, with the little sway of a hand.
2. **`wandsim` plays the path to the real fit.** It is the device's own fitting code and its own light code,
   the very objects Hubba links, running on a computer with the sixteen sensors made of software and a made-up
   magnet moved along the path over them. Out come the lines Hubba would have handed the desktop, and the
   light it would have laid over the picture.
3. **Those lines are played to a second desktop on the device** that nobody sees: the real guyghtOS, on a
   hidden screen with folders of its own, so that nothing it does reaches the panel or the owner's files. Its
   screen is filmed thirty times a second. (A scene with nothing on the screen but the light needs no device at
   all.)
4. **`film.py` puts it together** in the order Hubba does: the screen's picture, the light over it, then every
   pixel as an LED: a round dot with a little of its light spilling onto its neighbours. Last, the wand is
   drawn where the path had it, which is where the magnet really was, not where the fit found it. What the
   light does under it is the device's own answer.

**How to read one.** The stick is drawn pulled back along its own length by its height over the glass. So the
gap between its tip and its light is how high it is held, and tip on the light is a touch.

**What they are not.** They are not photographs, and the LEDs' real brightness, colour and glare are not in
them: for those, look at [the filmed ones](photos.md#in-use). The light's settings are the ones on the one real device, copied on 2026-12-28. The fit runs on a
computer's clock, not the board's, so its timing is only close.

The tools are in [Beagle/sim/](../Beagle/sim/): `scenes.py` (the scenes), `wandsim.cpp`, `desk.sh` and
`record.py` (the hidden desktop and its filming), `film.py`. The case's pictures are made the same honest way,
from the printable files themselves: [the case](case.md).
