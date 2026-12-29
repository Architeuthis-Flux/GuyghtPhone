# Guyght Phone

**A phone that does none of the necessary parts.**

<p align="center">
  <img src="media/photos/front.jpg" width="720" alt="The Guyght Phone standing on a cluttered workbench: a black case around an LED panel that shows a list in large pixels: Games, Apps, System, Tools, Settings, Help">
</p>
<p align="center">
  <img src="media/filmed/glow.gif" width="330" alt="Filmed: a hand moves a brass wand over the dark panel, and a streak of coloured light follows its tip and fades behind it">
  &nbsp;&nbsp;
  <img src="media/screens/home.gif" width="290" alt="The list, simulated: a wand comes down over it, the word under its tip turns rainbow, and a tap opens a folder">
</p>
<p align="center"><sub>Top: the real one, on the bench it was built on. Below left: filmed, the wand's light following its tip. Below right: its list, simulated (see the note under the films).</sub></p>

Some phones are built to do only what a phone needs to. This one does none of that and only the very extra
things. It makes no calls, sends no messages and knows no directions. It has a falling-sand toy, a circuit
simulator and a three-body problem.

It was made as a gift for a friend named Guy, and as an excuse to use every nice input part in the drawer.

## What it is

- **A screen made of LEDs you can count:** 135 across, 160 down, the kind of panel made for video walls.
- **A magnet on a stick for a pointer.** Sixteen sensors behind the screen find the wand in three dimensions.
  Hover and the pointer follows, with a glow under the tip. Touch the glass and that is a tap.
- **Things to turn, roll and press:** a clicky drum, a trackball, a brightness knob that hides, and two chunky
  buttons out of a 1993 Jeep Grand Cherokee's radio.
- **Relays that click under your fingers,** because that is what a relay is for.
- **A small Linux computer behind it all,** drawing a desktop called guyghtOS: a list, some twenty apps and
  games, and a help page for each.

| | | | |
|:-:|:-:|:-:|:-:|
| ![Paint: the wand draws with the rainbow pen, a wave across the canvas and then a loop](media/screens/paint.gif) | ![Sand: sand pours from the wand's tip and piles up](media/screens/sand.gif) | ![3 Body: coloured discs with fading tails swing toward the wand](media/screens/3body.gif) | ![The wand's light alone on a dark screen: a coloured spot follows the tip and leaves sparks](media/screens/light.gif) |
| **Paint.** A black canvas, and a touch draws. | **Sand.** Pour things and see what they do to each other. | **3 Body.** The wand is one more body, and it pulls. | **The wand's light.** It follows the tip and changes with its height and speed. |

*The four films above are simulations, not footage. The device's own tracking and light code is fed a made-up magnet,
the device's own desktop is filmed off-screen, and the result is shown as LEDs with the wand drawn in. The gap
between the drawn stick's tip and its light is how high it is held: tip on the light is a touch.
[How they are made](docs/how-it-works.md#how-the-films-on-these-pages-are-made). The JPGs are real photos.*

| | | | |
|:-:|:-:|:-:|:-:|
| ![Filmed: the wand touches Paint in the Apps list, a canvas opens, and the wand draws a line and a loop in changing colours](media/filmed/paint.gif) | ![Filmed: the device with a Sand picture on it is turned onto its side in the hand and stood up again, and what was poured runs to whichever edge is down](media/filmed/sand-tilt.gif) | ![Filmed: the whole panel filled with a moving pattern, green specks and then coloured spirals, with lines of menu along the bottom](media/filmed/hubba.gif) | ![Filmed from above: the device is turned in the hand and the bearing under the compass rose on its screen changes](media/filmed/motion.gif) |
| **Paint, filmed.** A touch on its name, and the wand draws. | **Sand, tipped.** It knows which way is down. | **Hubba's patterns.** The whole panel, for its own light. | **The compass.** Turn it and the bearing goes round. |

*These four are camera footage of the one that exists, from 2026-12-29. There are more, and photos of its
inside and its build: [the real one](docs/photos.md).*

| | Guyght Phone |
|---|---|
| Calls, texts, maps, music | no |
| Pixels | 21,600, each one soldered on by somebody else |
| Pointer | a magnet on a stick, tracked in 3D by sixteen Hall sensors behind the screen |
| Controls | drum, trackball, A, B, a hiding knob, one button |
| Haptics | two relays, clicking |
| Computer | PocketBeagle 2 running Debian; the panel is driven from its two PRUs |
| Desktop | guyghtOS: a list, some twenty apps and games, a help page for each |
| Battery | one cell, a slide switch and good intentions |

## Pick your way in

| You | Start here |
|---|---|
| **just want to look** | [The tour](docs/tour.md): every app and game, in pictures. Then [the real one](docs/photos.md) in photos and short films, and [the build as a film](docs/timelapse.md). |
| **are holding the phone** | [The user guide](docs/user-guide.md): the controls, your first five minutes, and what to do when it misbehaves. |
| **were handed one of these panels** | They were given out at Supercon: a 160 x 135, 1.25 mm pitch LED module with 50 MBI5353 driver chips on the back and an FPC-26 connector. [The microcontroller build](docs/rp2350-build.md) lights one with a single RP2350 board and twenty wires. |
| **want to build the whole handheld** | [The hardware](docs/build-hardware.md), then [the software](docs/build-software.md), with [the case](docs/case.md) to print. Read [what is not known](docs/open-questions.md) before copying anything that carries current. |
| **want to add an app** | [Adding to it](docs/developing.md): tools, apps, and the files it talks through. |
| **want to know how it works** | [How it works](docs/how-it-works.md): the panel, the wand, the desktop, the clicks. |

All of the pages, with a picture each: [docs/](docs/README.md).

## What is in here

| Folder | What you will find |
|---|---|
| [docs/](docs/) | the guides. Start at [docs/README.md](docs/README.md) |
| [docs/apps/](docs/apps/) | a help page for every app and game: the same words the device shows under Help |
| [media/](media/) | photos, the films of the screen, the case drawn in 3D, the build as a timelapse. [media/README.md](media/README.md) says which is which |
| [mech/](mech/) | the case's printed parts, as they came off the printer queue. [docs/case.md](docs/case.md) shows what each is |
| [src/](src/) | Hubba, the panel firmware: shared by the microcontroller build and the PocketBeagle build |
| [Beagle/](Beagle/) | the PocketBeagle 2 side: `hubba.cpp`, the PRU programs, the sensors and the wand's fit, the controls, the wiring pages and the scripts that draw them |
| [Beagle/desk/](Beagle/desk/) | guyghtOS: the desktop, the apps, their help pages |
| [Beagle/sim/](Beagle/sim/) | the simulated wand and the film maker: where the films in these pages come from |
| [tools/](tools/) | the computer's side: send a video, turn the knob, mirror a screen |
| [test/](test/) | checks of the shared firmware that run on a computer |
| [site/](site/) | the script that makes the web pages from docs/ |
| [scripts/](scripts/) | the script that refreshes this repo from the working folder |
| [archive/](archive/) | older plans and pages, kept for the record; nothing there is current |

The source folders are laid out the way the device itself has them (it builds from `~/GuyghtPhone/Beagle`), so
they stay as they are. The guides, the pictures and the site are this repo's own.

## Where it is going

One board in place of two hundred wires: a socket for the computer, the panel on a flat cable, battery
management, magnetometer tiles, and a second connector for the common HUB75 panels.
[docs/roadmap.md](docs/roadmap.md).

## The honest part

- One unit exists. It is hand-wired, and the guides were written from it afterwards. Where something was never
  measured or never seen working, the page says so.
- This repo is a clean copy of a working folder: `scripts/sync_from_hubba.sh` refreshes the sources.
- **Licence:** the same three as Jumperless, by kind of work: the code is under MIT, the hardware (the case's
  files, the wiring) under CERN-OHL-W v2, and the guides, pictures and films under CC BY 4.0. All three texts are
  in [LICENSE](LICENSE). Three parts are made from other people's work and keep their licences: Circuit (GNU GPL
  2 or later), Semi (GNU GPL 3) and the window manager mlvwm (its own terms).
  [Which files](docs/open-questions.md#licences).
- The wand is a first look at how Jumperless V6 will track a probe. Jumperless: [jumperless.org](https://jumperless.org).
- Not affiliated with Light or the Light Phone. The name is a joke made with affection.
