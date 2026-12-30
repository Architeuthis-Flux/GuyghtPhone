# The guides

These are the guides for the Guyght Phone. Only one Guyght Phone exists, so I wrote all of this from that one
unit, and each page says what I tested and what I didn't.

If you're new here, start with [the tour](tour.md).

## Look

| | | |
|---|---|---|
| <img src="../media/screens/home.png" width="96" alt="The first list on the panel, simulated"> | **[The tour](tour.md)** | Every app and game, with a film or a picture of each and things to try with the wand. |
| <img src="../media/screens/light.png" width="96" alt="The wand's light on a dark screen, simulated"> | **[How it works](how-it-works.md)** | The panel, the magnet wand, the desktop and the clicks. Also how the films on these pages are made. |
| <img src="../media/photos/front-stand.jpg" width="96" alt="The Guyght Phone leaning on its stand, its list lit"> | **[The real one](photos.md)** | Photos and short films of the device, its screen in use, its inside and its build. |
| <img src="../media/timelapse/poster.jpg" width="96" alt="The lit panel propped on a box on a workbench"> | **[The build as a film](timelapse.md)** | The build on the workbench, December 11 to 28, in two minutes. |

## Use one

| | | |
|---|---|---|
| <img src="../media/device.jpg" width="96" alt="The Guyght Phone showing its list of apps"> | **[The user guide](user-guide.md)** | The controls, your first five minutes, power, and what to do when it misbehaves. |
| <img src="../media/screens/help.png" width="96" alt="A help page on the panel, simulated"> | **[A page for every app](apps/)** | The same words the device shows under Help. The [tour](tour.md) has the pictures. |
| <img src="../media/screens/tools.png" width="96" alt="The Tools list on the panel, simulated"> | **[Adding to it](developing.md)** | Tools, apps, what the controls send, and the files it talks through. |
| <img src="../media/try-it-window.png" width="96" alt="guyghtOS in a window on a computer"> | **[Try it on your own computer](try-it.md)** | guyghtOS in a window with the mouse as the wand: in a browser with Docker, ready built for Linux, or from source. |

## Build one

| | | |
|---|---|---|
| <img src="pictures/new-patterns.png" width="96" alt="Six of the panel's light patterns"> | **[The microcontroller build](rp2350-build.md)** | The quick way to light the panel, with one RP2350 board and twenty wires. Also the reference for the panel itself. |
| <img src="../media/back-sensors.jpg" width="96" alt="The back of the panel: a small computer board and hand-soldered wires going out to sensor boards"> | **[The handheld's hardware](build-hardware.md)** | Parts, every connection, the clickers, power, USB. |
| <img src="../media/pocketbeagle.jpg" width="96" alt="A PocketBeagle 2 with a red USB cable and three wires"> | **[The handheld's software](build-software.md)** | From a Debian card to the desktop on the LEDs. |
| <img src="../media/models/family.png" width="96" alt="The case's printed parts, drawn side by side"> | **[The case](case.md)** | The printed parts in 3D, what each file is and how they go together. |
| <img src="../media/cutoff-switch.jpg" width="96" alt="Two blue relays under a tangle of wires"> | **[What is not known](open-questions.md)** | What was never measured, never traced or never tried. Read it before copying anything that carries current. |
| <img src="../media/inside.jpg" width="96" alt="The inside of the case: a computer board, a battery and wires everywhere"> | **[Where it is going](roadmap.md)** | One board instead of the wires, magnetometer tiles, and common LED panels. |

The wiring drawings are made by scripts from the program's own pin tables and live beside the code:
[wiring-guide.html](../Beagle/wiring-guide.html) (everything on one page),
[wiring.html](../Beagle/wiring.html), [tmag-wiring.html](../Beagle/tmag-wiring.html),
[controls-wiring.html](../Beagle/controls-wiring.html), [usb-guide.html](../Beagle/usb-guide.html),
[mosfet-switch.html](../Beagle/mosfet-switch.html). GitHub only shows you their source, so open them from a
checkout or on the web copy of these guides.

## The long references, beside the code

| | |
|---|---|
| [../Beagle/README.md](../Beagle/README.md) | Hubba on the PocketBeagle: how the panel is driven, the sensors, the fit |
| [../Beagle/desk/README.md](../Beagle/desk/README.md) | guyghtOS in full: skins, every app, every setting |
| [../Beagle/TOOLS.md](../Beagle/TOOLS.md) | writing tools and apps |
| [../Beagle/START-HERE.md](../Beagle/START-HERE.md) | the one page that ships in the device's home folder |
| [../Beagle/sim/](../Beagle/sim/) | the simulated wand and the film maker |

I wrote the first three while I was still building the thing, so they describe some stuff the way it used to be.
If one of them disagrees with a guide on this page, the guide is the newer one.

*The small pictures of the screen alone on this page are stills from simulations. [How they're
made](how-it-works.md#how-the-films-on-these-pages-are-made). Real photos and films of the screen are in
[the real one](photos.md).*
