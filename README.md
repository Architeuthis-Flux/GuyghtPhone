# Guyght Phone

**A phone that does none of the necessary parts.**

<p align="center">
  <img src="media/photos/studio-front.jpg" width="345" alt="The Guyght Phone from the front on a white table: a black case round an LED panel showing a list in big pixels (Games, Apps, System, Tools, Settings, Help) under the word guyghtOS, with a brass wand standing in the case's left edge">
  &nbsp;
  <img src="media/photos/studio-wand.jpg" width="440" alt="A hand holds the brass wand over the dark panel, and a wide swirl of coloured light with bright specks lies where its tip has been">
</p>
<p align="center">
  <img src="media/filmed/glow.gif" width="330" alt="Filmed: a hand moves a brass wand over the dark panel, and a streak of coloured light follows its tip and fades behind it">
  &nbsp;&nbsp;
  <img src="media/screens/home.gif" width="290" alt="The list, simulated: a wand comes down over it, the word under its tip turns rainbow, and a tap opens a folder">
</p>
<p align="center"><sub>Top: the real thing with its wand stowed in the side, and the light the wand leaves behind it in Glow. Below left: filmed, the light following the wand's tip. Below right: a simulation of the home list (see the note under the films).</sub></p>

The Light Phone only does the necessary parts of a phone. The Guyght Phone does none of the necessary parts and
only the very extra ones. It can't make calls, send texts or give directions. It does have a magic wand, a
falling-sand toy, a circuit simulator and a three-body problem.

I built it as a gift for my friend Guy, and mostly as an excuse to use all the cool input parts I had. There's
only one of them. I hand-wired it and wrote these guides from it afterwards, so a few things were never measured
or tested, and each page says which.

## What it is

- **The screen** is a 135 x 160 LED panel, the kind made for video walls. Someone was giving them out at
  Supercon, so if you got one too, [this will light it](docs/rp2350-build.md).
- **The pointer** is a wand, which is a magnet on a stick. Sixteen Hall sensors behind the LEDs track it in three
  dimensions, so hovering moves the pointer (with a glow under the tip) and touching the glass is a tap. It's a
  teaser for how [Jumperless](https://jumperless.org) V6 will track its probe.
- **The brightness knob** is a click-in, click-out potentiometer. Push it and it pops out of the top edge so you
  can turn it, then push it again and it clicks back in and hides.

  <img src="media/filmed/knob-close.gif" width="330" alt="Filmed: a finger pushes at the top edge and a small metal knob pops up out of it; turned, the list on the panel dims and brightens again; pushed once more, the knob sits flush with the edge">

- **The other controls** are a clicky drum encoder, a trackball, and two chunky buttons from the radio of a 1993
  Jeep Grand Cherokee.
- **The haptics** are two relays that are only there to click. Each one also flashes an LED nood when it does.
- **The computer** is a PocketBeagle 2 running a little desktop called guyghtOS, which is a list of some twenty
  apps and games with a help page for each.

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
guides, the pictures and the site only exist in this repo, which is a clean copy of my working folder
(`scripts/sync_from_hubba.sh` refreshes the sources).

## Where it is going

I might make a PCB for this, so it's one board instead of two hundred wires: a socket for the PocketBeagle, the
panel on a flat cable, battery management, magnetometer tiles and a second connector for the more common HUB75
panels. See [docs/roadmap.md](docs/roadmap.md).

## Licence

The same three as Jumperless. The code is under MIT, the hardware (the case's files, the wiring) under CERN-OHL-W
v2, and the guides, pictures and films under CC BY 4.0. All three texts are in [LICENSE](LICENSE). Three parts are
built on other people's work and keep their licences: Circuit (GNU GPL 2 or later), Semi (GNU GPL 3) and the
window manager mlvwm (its own terms). [Which files](docs/open-questions.md#licences).

*Not affiliated with Light or the Light Phone. The name is an affectionate joke.*
