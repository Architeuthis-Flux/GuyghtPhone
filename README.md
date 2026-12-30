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
<p align="center"><sub>Top: a photo of it on the bench it was built on. Below left: filmed, the wand's light following its tip. Below right: a simulation of its list (see the note under the films).</sub></p>

Some phones only do the necessary parts of a phone. This one does none of those and only the very extra ones.
It can't make calls, send texts or give directions. It does have a falling-sand toy, a circuit simulator and a
three-body problem.

I made it as a gift for my friend Guy, and as an excuse to use all the cool input parts I had.

## What it is

- **Screen:** an LED panel 135 pixels across and 160 down, the kind made for video walls.
- **Pointer:** a wand, which is a magnet on a stick. Sixteen sensors behind the screen track it in three dimensions.
  Hovering moves the pointer and puts a glow under the tip, and touching the glass is a tap.
- **Controls:** a clicky drum encoder, a trackball, a brightness knob that pushes in to hide, and two chunky
  buttons from the radio of a 1993 Jeep Grand Cherokee.
- **Haptics:** two relays that are only there to click.
- **Computer:** a small Linux board running a desktop called guyghtOS, which is a list of some twenty apps and
  games with a help page for each.

| | | | |
|:-:|:-:|:-:|:-:|
| ![Paint: the wand draws with the rainbow pen, a wave across the canvas and then a loop](media/screens/paint.gif) | ![Sand: sand pours from the wand's tip and piles up](media/screens/sand.gif) | ![3 Body: coloured discs with fading tails swing toward the wand](media/screens/3body.gif) | ![The wand's light alone on a dark screen: a coloured spot follows the tip and leaves sparks](media/screens/light.gif) |
| **Paint.** Touch the canvas to draw. | **Sand.** Pour different materials and watch them react. | **3 Body.** The wand acts as one more body and pulls the others. | **The wand's light.** It follows the tip and changes with height and speed. |

*The four films above are simulations. The device's tracking and light code runs on a made-up magnet, the
desktop is captured off-screen, and the result is drawn as LEDs with a wand added. The gap between the wand's
tip and its light shows how high it is held, and when they meet it is touching.
[How they are made](docs/how-it-works.md#how-the-films-on-these-pages-are-made). The JPGs are real photos.*

| | | | |
|:-:|:-:|:-:|:-:|
| ![Filmed: the wand touches Paint in the Apps list, a canvas opens, and the wand draws a line and a loop in changing colours](media/filmed/paint.gif) | ![Filmed: the device with a Sand picture on it is turned onto its side in the hand and stood up again, and what was poured runs to whichever edge is down](media/filmed/sand-tilt.gif) | ![Filmed: the whole panel filled with patches of colour that push into one another, with lines of menu along the bottom](media/filmed/hubba.gif) | ![Filmed from above: the device is turned in the hand and the bearing under the compass rose on its screen changes](media/filmed/motion.gif) |
| **Paint, filmed.** The wand opens Paint from the list and draws. | **Sand, tipped.** Tip the device and the sand runs to the low side. | **Hubba's patterns.** A pattern filling the whole panel. | **The compass.** The bearing changes as the device turns. |

*These four were filmed on the real device on 2026-12-29. There are more, along with photos of its inside and
its build, in [the real one](docs/photos.md).*

| | Guyght Phone |
|---|---|
| Calls, texts, maps, music | no |
| Pixels | 21,600 |
| Pointer | a magnet on a stick, tracked in 3D by sixteen Hall sensors behind the screen |
| Controls | drum, trackball, A, B, a hiding knob, one button |
| Haptics | two relays |
| Computer | PocketBeagle 2 running Debian; the panel is driven from its two PRUs |
| Desktop | guyghtOS, a list of some twenty apps and games with a help page for each |
| Battery | one cell with a cutoff slide switch |

## Pick your way in

| You | Start here |
|---|---|
| **just want to look** | [The tour](docs/tour.md) has every app and game in pictures. [The real one](docs/photos.md) has photos and short films of the device, and [the build as a film](docs/timelapse.md) is a two-minute timelapse. |
| **are holding the phone** | [The user guide](docs/user-guide.md) covers the controls, your first five minutes, and what to do when it misbehaves. |
| **were handed one of these panels** | They were given out at Supercon. It's a 160 x 135, 1.25 mm pitch LED module with 50 MBI5353 driver chips on the back and an FPC-26 connector. [The microcontroller build](docs/rp2350-build.md) lights one with a single RP2350 board and twenty wires. |
| **want to build the whole handheld** | [The hardware](docs/build-hardware.md), then [the software](docs/build-software.md), with [the case](docs/case.md) to print. Read [what is not known](docs/open-questions.md) before copying anything that carries current. |
| **want to add an app** | [Adding to it](docs/developing.md) covers tools, apps, and the files it talks through. |
| **want to know how it works** | [How it works](docs/how-it-works.md) explains the panel, the wand, the desktop and the clicks. |

All of the pages, with a picture each: [docs/](docs/README.md).

## What is in here

| Folder | What you will find |
|---|---|
| [docs/](docs/) | the guides. Start at [docs/README.md](docs/README.md) |
| [docs/apps/](docs/apps/) | a help page for every app and game: the same words the device shows under Help |
| [media/](media/) | photos, films of the screen, the case drawn in 3D and the build timelapse. [media/README.md](media/README.md) says which is which |
| [mech/](mech/) | the files for the case's printed parts. [docs/case.md](docs/case.md) shows what each one is |
| [src/](src/) | Hubba, the panel firmware: shared by the microcontroller build and the PocketBeagle build |
| [Beagle/](Beagle/) | the PocketBeagle 2 side: `hubba.cpp`, the PRU programs, the sensors and the wand's fit, the controls, the wiring pages and the scripts that draw them |
| [Beagle/desk/](Beagle/desk/) | guyghtOS: the desktop, the apps, their help pages |
| [Beagle/sim/](Beagle/sim/) | the simulated wand and the film maker: where the films in these pages come from |
| [tools/](tools/) | the computer's side: send a video, turn the knob, mirror a screen |
| [test/](test/) | checks of the shared firmware that run on a computer |
| [site/](site/) | the script that makes the web pages from docs/ |
| [scripts/](scripts/) | the script that refreshes this repo from the working folder |
| [archive/](archive/) | older plans and pages. Nothing there is current |

The source folders are laid out the same way as on the device (it builds from `~/GuyghtPhone/Beagle`). The
guides, the pictures and the site only exist in this repo.

## Where it is going

The plan is one board instead of two hundred wires, with a socket for the computer, the panel on a flat cable,
battery management, magnetometer tiles and a second connector for common HUB75 panels. See
[docs/roadmap.md](docs/roadmap.md).

## Notes

- There is only one of these. It is hand-wired and the guides were written from it afterwards, so some things
  were never measured or tested. Each page says which.
- This repo is a clean copy of a working folder: `scripts/sync_from_hubba.sh` refreshes the sources.
- **Licence:** the same three as Jumperless. The code is under MIT, the hardware (the case's files, the
  wiring) under CERN-OHL-W v2, and the guides, pictures and films under CC BY 4.0. All three texts are
  in [LICENSE](LICENSE). Three parts are made from other people's work and keep their licences: Circuit (GNU GPL
  2 or later), Semi (GNU GPL 3) and the window manager mlvwm (its own terms).
  [Which files](docs/open-questions.md#licences).
- The wand is a teaser for how [Jumperless](https://jumperless.org) V6 will track its probe.
- Not affiliated with Light or the Light Phone. The name is an affectionate joke.
