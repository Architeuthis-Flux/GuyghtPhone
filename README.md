# Guyght Phone

**A phone that does none of the necessary parts.**

Some phones are built to do only what a phone needs to. This one does none of that and only the very extra
things: a 135 x 160 LED panel for a screen, a magnet wand for a pointer, a clicky drum, a trackball, a
brightness knob that hides, two chunky buttons out of a 1993 Jeep Grand Cherokee's radio, and relays that click
under your fingers. It makes no calls, sends no messages and knows no directions. It has a falling-sand toy, a
circuit simulator and a three-body problem.

It was made as a gift for a friend named Guy, and as an excuse to use every nice input part in the drawer. The
wand is a first look at how Jumperless V6 will track a probe.

![The Guyght Phone: an LED panel in a black case showing its list of apps](media/device.jpg)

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

## If you have one of these panels

They were handed out at Supercon: a 160 x 135, 1.25 mm pitch LED module with 50 MBI5353 driver chips on the
back and an FPC-26 connector. Everything needed to light one is here.

- **Fastest:** [docs/rp2350-build.md](docs/rp2350-build.md). One RP2350 board and twenty wires: patterns, an
  on-screen menu, pictures sent from a computer.
- **The whole handheld:** [docs/build-hardware.md](docs/build-hardware.md), then
  [docs/build-software.md](docs/build-software.md).
- **What is still unknown or untested:** [docs/open-questions.md](docs/open-questions.md). Read it before
  copying anything that carries current.

## Using one

- [docs/user-guide.md](docs/user-guide.md): the controls, power, and what to do when it misbehaves.
- [docs/apps/](docs/apps/): a page for every app and game. The same pages are on the device under Help.
- [docs/developing.md](docs/developing.md): tools, apps, the files it talks through.

## What is in here

| Folder | |
|---|---|
| [src/](src/) | Hubba, the panel firmware: shared by the RP2350 build and the PocketBeagle build |
| [Beagle/](Beagle/) | the PocketBeagle 2 side: `hubba.cpp`, the PRU programs, the sensors and the wand's fit, the controls, the wiring pages and the scripts that draw them |
| [Beagle/desk/](Beagle/desk/) | guyghtOS: the desktop, the apps, their help pages |
| [tools/](tools/) | the computer's side: send a video, turn the knob, mirror a screen |
| [mech/](mech/) | the case's printed parts |
| [docs/](docs/) | the current guides |
| [media/](media/) | photos, and the build as a timelapse |
| [archive/](archive/) | older plans and pages, kept for the record; nothing there is current |
| [site/](site/) | the script that makes the web pages from docs/ |

## Where it is going

One board in place of two hundred wires: a socket for the computer, the panel on a flat cable, battery
management, magnetometer tiles, and a second connector for the common HUB75 panels.
[docs/roadmap.md](docs/roadmap.md).

## Notes

- One unit exists. It is hand-wired, and the guides were written from it afterwards.
- This repo is a clean copy of a working folder: `scripts/sync_from_hubba.sh` refreshes the sources.
- No licence has been chosen yet; see the end of [docs/open-questions.md](docs/open-questions.md) for the
  other people's work it builds on.
- Not affiliated with Light or the Light Phone. The name is a joke made with affection.
- Jumperless: [jumperless.org](https://jumperless.org).
