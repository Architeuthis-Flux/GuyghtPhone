# The case

The Guyght Phone lives in a printed case, which is a shell that the LED panel lies in and a back that closes it.
Every file for it is in [mech/](../mech/). This page shows what each one is, so you can find the ones you want
before you open a slicer.

![The shell with its deep back on, turning](../media/models/together.gif)

*The shell (grey) with the deep back on it, seen from behind. It's drawn from the files themselves by
[media/make/render3d.py](../media/make/render3d.py), and the colours are only the drawing's (the plastic is black).
[The same as a film](../media/models/together.mp4).*

| | | |
|:-:|:-:|:-:|
| <img src="../media/photos/back.jpg" width="250" alt="The back of the real device, held in a hand: black plastic with a round emblem cut through near the top, a slit across the middle where a flap is hinged, and coloured light from inside showing through both"> | <img src="../media/photos/stand.jpg" width="250" alt="The real device from the side and a little behind, propped up by a thick black flap folded out of its back, the brass wand in a slot in its edge"> | <img src="../media/photos/build-shell.jpg" width="250" alt="The printed shell lying empty on a workbench: a black frame with screw bosses round a large opening"> |
| The printed back on the device, 2026-12-29. | The same back's flap folded out: it is a stand. | The shell before anything was in it, 2026-12-25. |

*Photos of the real plastic, which is black. [More of the real one](photos.md).*

**Want to turn it yourself?** [The case in 3D](../media/models/viewer.html) is a page with every part to drag
about and pull apart. Its list starts with the case standing on its flap, which is the one you can turn on the
main page. It needs a web server under it, so it works on the website (GitHub's file view won't run it).

## The parts

![Shell, flat cover, deep back and newest back, side by side](../media/models/family.png)

There are two kinds of part, and I drew more than one version of each.

### The shell

It's a frame 190.4 x 211 mm and 26.1 mm thick. The panel is about 169 x 200 mm (135 x 160 LEDs, 1.25 mm apart), and
it lies in the shell's front, which is the hollow side in the second picture below. The back of the shell is mostly
one big opening, and that's how you get at the electronics.

| From behind | From the front, where the screen goes |
|---|---|
| ![The shell from behind](../media/models/shell.png) | ![The shell turned over](../media/models/shell-inside.png) |

![The shell, turning](../media/models/shell.gif)

The newest whole shell is [`HubbaShell copy.3mf`](../mech/HubbaShell%20copy.3mf), saved on 2026-12-14. It has vent
slots along two edges, which the two earlier ones (`Body3.3mf`, `Body17.3mf`) don't have.

**It's cut into pieces for printing.** Corner to corner the shell is 284 mm, which is more than a lot of printers
can do in one go, so I also saved every version of it as two or four pieces. These four make the newest shell:

![The newest shell as four pieces, moved a little apart](../media/models/pieces.png)

*`Body255.3mf`, `Body247.3mf`, `Body240.3mf` and `Body261.3mf`, each where the design has it and then moved 14 mm
out so the cuts show.*

### The back

I've drawn three backs, and they all go over the same opening.

| | |
|---|---|
| ![The flat cover](../media/models/cover.png) | **The flat cover**, [`HubbaCover.3mf`](../mech/HubbaCover.3mf), 2026-12-14. 130.4 x 167.9 mm and 5.7 mm thick, with an emblem cut through it and a loop at one end. Saved thirteen seconds after the newest shell, which suggests the two were drawn as a pair. |
| ![The deep back](../media/models/back.png) | **The deep back**, 2026-12-23: the same footprint (130.4 x 167.6 mm), but 14.1 mm deep, which leaves room behind the panel. It comes as two halves, [`back (1).3mf`](../mech/back%20%281%29.3mf) and [`back.3mf`](../mech/back.3mf) (the two reds here), and a day later as three pieces (`back (2) (1)`, `back (2)`, `back (2) (2)`). |
| ![The newest back](../media/models/newback.png) | **The newest back**, 2026-12-27: three files, [`back (1) (1).3mf`](../mech/back%20%281%29%20%281%29.3mf) (red, with the emblem), [`back (1) (1) (1) (3).3mf`](../mech/back%20%281%29%20%281%29%20%281%29%20%283%29.3mf) (green, a strip with two pegs) and [`back (1) (1) (2).3mf`](../mech/back%20%281%29%20%281%29%20%282%29.3mf) (yellow, a flap standing at an angle on a hinge barrel). The flap is a stand: folded out, it props the phone up. |

![The deep back, turning](../media/models/back.gif)

**Which back is on the device?** In the photos of 2026-12-29 at the top of this page it's the newest one, with the
stand. Measured in the photo against the shell's 190 mm, the back is about 150 mm wide where the deep back is
130, and it's three parts like the files of 2026-12-27: an emblem part about 75 mm tall, a strip under it, and
a flap that folds out. I haven't taken it off and compared it with the files. (On 2026-12-28 the one I had fitted
was the deep back, the two halves of 2026-12-23.)

## Put together

All the files were saved out of one design and keep its coordinates, so drawing them where they are puts each
part in its place, and nothing here had to be placed by eye.

| The shell with... | |
|---|---|
| the deep back | ![Shell and deep back](../media/models/together.png) |
| the flat cover | ![Shell and flat cover](../media/models/together-flat.png) |
| the newest back, its flap standing open as the file has it | ![Shell and the newest back](../media/models/together-new.png) |

![The shell and the newest back, turning](../media/models/together-new.gif)

And here's the deep back lifted 70 mm off the shell, to show how they meet:

![The deep back lifted off the shell](../media/models/apart.png)

The turns are also films, which are smoother than the pictures above: [shell](../media/models/shell.mp4),
[deep back](../media/models/back.mp4), [shell and deep back](../media/models/together.mp4),
[shell and newest back](../media/models/together-new.mp4).

### Standing on its flap

| | |
|:-:|:-:|
| ![The case drawn standing on a table, from the front: a black frame round the panel, which shows the first list, leaning back on a flap behind it](../media/models/standing.png) | ![The same from behind: the grey shell leaning on a yellow flap that folds out under the green strip and the red part with the emblem](../media/models/standing-back.png) |
| From the front, in black like the real plastic, with the first list on the screen. | From behind, in the drawing's colours. The yellow flap is the stand. |

*These two are drawn from the same files as everything else here. The case stands on its bottom edge and leans
back on the end of the flap, with the flap at the angle its file has it, and that puts the screen 33 degrees back
from upright. I haven't measured the lean on the real one. The screen is a still from the
[simulated film](how-it-works.md#how-the-films-on-these-pages-are-made) of the first list, laid into the hollow
in the shell's front. The wand, the controls and everything else that isn't printed are missing.*

## Opening the files

- **On GitHub:** the two STL files open in GitHub's own 3D viewer when you click them:
  [`hubbashell.stl`](../mech/hubbashell.stl) (3.2 MB, an early shell with a plain plate in its back) and
  [`hubbashell (~recovered).stl`](../mech/hubbashell%20%28~recovered%29.stl) (1.5 MB, the second shell). GitHub
  doesn't draw 3MF files.
- **3MF:** any slicer opens them, and so does most 3D software. The files are in millimetres.
- **Parts come in where the design has them**, so each one needs laying flat on the bed in the slicer.
- **The names are the design program's own.** `Body247` is just what it called that body, and `back (1) (1)` is
  what saving a file a second time does to a name. Use the table below to find the one you want.

## Every file

Oldest first. The dates are when I saved each one out of the design. "Sure" means the file itself shows it (its
shape, its size, or points it shares with the whole it was cut from); "likely" rests on sizes and dates; a guess
is marked as one. The pictures all look from the same place, so a piece sits in its picture where it sits in the
shell. Two contact sheets have all of them at a glance: [one](../media/models/all-files.png),
[two](../media/models/all-files-2.png).

| | File | Size, mm | Saved | What it is | How sure |
|---|---|---|---|---|---|
| <img src="../media/models/thumbs/body3-3mf.png" width="130" alt=""> | [`Body3.3mf`](../mech/Body3.3mf) | 190.4 x 211 x 26.1 | 12-13 00:30 | The shell, first whole one. | sure |
| <img src="../media/models/thumbs/1-3mf.png" width="130" alt=""> | [`1.3mf`](../mech/1.3mf) | 82.5 x 109.8 x 26.1 | 12-13 00:55 | First shell, one of four pieces (with 3, 4 and 5). | likely |
| <img src="../media/models/thumbs/2-3mf.png" width="130" alt=""> | [`2.3mf`](../mech/2.3mf) | 131.3 x 149.5 x 5.7 | 12-13 00:56 | A plain plate that closes the back's opening. The same body as Body4.3mf. | sure |
| <img src="../media/models/thumbs/3-3mf.png" width="130" alt=""> | [`3.3mf`](../mech/3.3mf) | 134.9 x 119.3 x 26.1 | 12-13 00:56 | First shell, one of four pieces. | likely |
| <img src="../media/models/thumbs/4-3mf.png" width="130" alt=""> | [`4.3mf`](../mech/4.3mf) | 80.8 x 101.8 x 26.1 | 12-13 00:56 | First shell, one of four pieces. | likely |
| <img src="../media/models/thumbs/5-3mf.png" width="130" alt=""> | [`5.3mf`](../mech/5.3mf) | 175.4 x 114.4 x 26.1 | 12-13 00:56 | First shell, one of four pieces. | likely |
| <img src="../media/models/thumbs/hubbashell-stl.png" width="130" alt=""> | [`hubbashell.stl`](../mech/hubbashell.stl) | 190.4 x 211 x 26.1 | 12-13 01:35 | An early shell and its plain plate as one mesh. | sure |
| <img src="../media/models/thumbs/body17-3mf.png" width="130" alt=""> | [`Body17.3mf`](../mech/Body17.3mf) | 190.4 x 211 x 26.1 | 12-13 11:05 | The shell, second whole one (no vent slots yet). | sure |
| <img src="../media/models/thumbs/hubbashell-recovered-stl.png" width="130" alt=""> | [`hubbashell (~recovered).stl`](../mech/hubbashell%20%28~recovered%29.stl) | 190.4 x 211 x 26.1 | 12-13 11:05 | The second shell as an STL. | likely |
| <img src="../media/models/thumbs/body19-3mf.png" width="130" alt=""> | [`Body19.3mf`](../mech/Body19.3mf) | 85.5 x 122.5 x 26.1 | 12-13 12:58 | Second shell, one of four pieces. | likely |
| <img src="../media/models/thumbs/body20-3mf.png" width="130" alt=""> | [`Body20.3mf`](../mech/Body20.3mf) | 108.9 x 98.5 x 26.1 | 12-13 12:58 | Second shell, one of four pieces. | likely |
| <img src="../media/models/thumbs/hubbashell-3mf.png" width="130" alt=""> | [`hubbashell.3mf`](../mech/hubbashell.3mf) | 190.4 x 211 x 26.1 | 12-13 12:58 | The second shell with its three quarter pieces and a plain plate, five bodies in one file. | sure |
| <img src="../media/models/thumbs/bb-3mf.png" width="130" alt=""> | [`bb.3mf`](../mech/bb.3mf) | 85.9 x 132.4 x 26.1 | 12-13 12:59 | Second shell, the fourth piece. | likely |
| <img src="../media/models/thumbs/body18-3mf.png" width="130" alt=""> | [`Body18.3mf`](../mech/Body18.3mf) | 97.6 x 82.1 x 26.1 | 12-13 12:59 | Second shell, one of four pieces (with Body19, Body20 and bb). | likely |
| <img src="../media/models/thumbs/body4-3mf.png" width="130" alt=""> | [`Body4.3mf`](../mech/Body4.3mf) | 131.3 x 149.5 x 5.7 | 12-13 12:59 | The plain plate again. | sure |
| <img src="../media/models/thumbs/body21-3mf.png" width="130" alt=""> | [`Body21.3mf`](../mech/Body21.3mf) | 175.6 x 122.5 x 26.1 | 12-13 18:10 | Second shell cut in two: one half (with Body24). | likely |
| <img src="../media/models/thumbs/body24-3mf.png" width="130" alt=""> | [`Body24.3mf`](../mech/Body24.3mf) | 188.4 x 132.4 x 26.1 | 12-13 18:10 | Second shell cut in two: the other half. | likely |
| <img src="../media/models/thumbs/hubbashell-copy-3mf.png" width="130" alt=""> | [`HubbaShell copy.3mf`](../mech/HubbaShell%20copy.3mf) | 190.4 x 211 x 26.1 | 12-14 14:41 | **The shell, newest whole one.** Vent slots along two edges. | sure it is the newest whole shell here |
| <img src="../media/models/thumbs/hubbacover-3mf.png" width="130" alt=""> | [`HubbaCover.3mf`](../mech/HubbaCover.3mf) | 130.4 x 167.9 x 5.7 | 12-14 14:42 | **The flat cover**, with the emblem and a loop. | sure |
| <img src="../media/models/thumbs/body240-3mf.png" width="130" alt=""> | [`Body240.3mf`](../mech/Body240.3mf) | 69.9 x 146.1 x 26.1 | 12-22 15:30 | **Newest shell, one of four pieces** (with Body247, Body255, Body261). | sure it is cut from the newest shell |
| <img src="../media/models/thumbs/body104-3mf.png" width="130" alt=""> | [`Body104.3mf`](../mech/Body104.3mf) | 175.6 x 111.5 x 26.1 | 12-22 15:31 | Newest shell: a half, from the day before the four pieces. | likely an earlier cut |
| <img src="../media/models/thumbs/body246-3mf.png" width="130" alt=""> | [`Body246.3mf`](../mech/Body246.3mf) | 100.3 x 111.5 x 26.1 | 12-22 15:41 | Newest shell: a corner, from the day before the four pieces. | likely an earlier cut |
| <img src="../media/models/thumbs/body247-3mf.png" width="130" alt=""> | [`Body247.3mf`](../mech/Body247.3mf) | 123.3 x 71.3 x 26.1 | 12-23 11:13 | **Newest shell, one of four pieces.** | sure it is cut from the newest shell |
| <img src="../media/models/thumbs/body239-3mf.png" width="130" alt=""> | [`Body239.3mf`](../mech/Body239.3mf) | 133.9 x 87.4 x 26.1 | 12-23 12:06 | Newest shell: the vent-slot piece cut a little longer, saved forty minutes before Body261. | likely an earlier try of Body261 |
| <img src="../media/models/thumbs/body261-3mf.png" width="130" alt=""> | [`Body261.3mf`](../mech/Body261.3mf) | 133.9 x 76.1 x 26.1 | 12-23 12:46 | **Newest shell, one of four pieces** (the one with the vent slots). | sure it is cut from the newest shell |
| <img src="../media/models/thumbs/body255-3mf.png" width="130" alt=""> | [`Body255.3mf`](../mech/Body255.3mf) | 69 x 141.7 x 26.1 | 12-23 12:47 | **Newest shell, one of four pieces.** | sure it is cut from the newest shell |
| <img src="../media/models/thumbs/back-1-3mf.png" width="130" alt=""> | [`back (1).3mf`](../mech/back%20%281%29.3mf) | 114.9 x 153.8 x 14.1 | 12-23 20:31 | **The deep back, one half** (with back.3mf). | sure the two make one back |
| <img src="../media/models/thumbs/back-3mf.png" width="130" alt=""> | [`back.3mf`](../mech/back.3mf) | 112.6 x 120.2 x 13.9 | 12-23 20:31 | **The deep back, the other half.** | sure the two make one back |
| <img src="../media/models/thumbs/back-2-1-3mf.png" width="130" alt=""> | [`back (2) (1).3mf`](../mech/back%20%282%29%20%281%29.3mf) | 130.4 x 77.6 x 14.1 | 12-24 10:58 | The deep back cut in three: one end. | likely |
| <img src="../media/models/thumbs/back-2-2-3mf.png" width="130" alt=""> | [`back (2) (2).3mf`](../mech/back%20%282%29%20%282%29.3mf) | 130.4 x 65.1 x 13 | 12-24 11:05 | The deep back cut in three: the other end. | likely |
| <img src="../media/models/thumbs/back-2-3mf.png" width="130" alt=""> | [`back (2).3mf`](../mech/back%20%282%29.3mf) | 130.4 x 61.7 x 13.6 | 12-24 11:05 | The deep back cut in three: the middle, with the emblem. | likely |
| <img src="../media/models/thumbs/back-1-1-2-3mf.png" width="130" alt=""> | [`back (1) (1) (2).3mf`](../mech/back%20%281%29%20%281%29%20%282%29.3mf) | 151 x 54.6 x 51.9 | 12-27 17:49 | **Newest back: the stand**, a flap on a hinge barrel, drawn folded out at an angle. | sure (I confirmed it, 2026-12-28) |
| <img src="../media/models/thumbs/back-1-1-1-3-3mf.png" width="130" alt=""> | [`back (1) (1) (1) (3).3mf`](../mech/back%20%281%29%20%281%29%20%281%29%20%283%29.3mf) | 151 x 44 x 12.3 | 12-27 18:20 | **Newest back: a strip across the middle**, with two pegs. | guess at its job |
| <img src="../media/models/thumbs/back-1-1-3mf.png" width="130" alt=""> | [`back (1) (1).3mf`](../mech/back%20%281%29%20%281%29.3mf) | 150.3 x 74.6 x 9 | 12-27 18:20 | **Newest back: the part with the emblem.** | sure it is the newest; by its width it is the one on the device in the photos of 2026-12-29 |

## Printing

There's no slicer profile in the repo, so layer height, material, infill and supports aren't recorded anywhere
here. The printer is, though. [`mech/flsun-sr-m503-2026-12-13.txt`](../mech/flsun-sr-m503-2026-12-13.txt)
is the settings memory of the FLSun Super Racer (a delta printer running Marlin bugfix-2.0.x), read out on
2026-12-13, the day the first shells were saved. It's there so the printer can be set up again, and it says:

| | |
|---|---|
| Filament | 1.75 mm |
| Steps per mm | X, Y, Z 80.00; extruder 410.00 |
| Fastest moves | X, Y 300 mm/s; Z 20 mm/s; extruder 30 mm/s |
| Acceleration | printing 3000, retracting 5000, travel 3000 mm/s2 |
| Delta geometry | rods 315.00 mm, radius 151.67 mm, height 318.42 mm, 160 segments a second |
| Endstop trims | X 0.00, Y -0.14, Z -1.22 |
| Heat presets | 220 C nozzle with a 60 C bed; 240 C nozzle with a 100 C bed |
| Probe offset | Z -16.20 mm |
| Linear advance | K 0.00 |
| Bed levelling | a 5 x 5 grid, from -0.201 to +0.179 mm |

My working folder (the one this repo is copied from) also holds slices of the shell's later pieces in a resin
printer's format (`.goo`), dated 2026-12-23. Sliced files are left out of the repo. I didn't write down which
pieces were printed on which machine.

## Making these pictures again

```
nice -n 15 python3 media/make/render3d.py
```

It takes about ten minutes on a laptop, and most of that is the turning ones. It needs Python with numpy and PIL,
plus ffmpeg for the turning ones, and no 3D program. It reads mech/ and writes media/models/.
`python3 media/make/render3d.py --check` tries the reader and the drawing on a cube first.
`python3 media/make/render3d.py standing` makes only the two standing pictures, in a few seconds, and `web` makes
the 3D page and its files. Both take the screen from `media/screens/home.mp4`, so they need ffmpeg too. Add a file to mech/ and
it shows up in the sheets by itself. To give it a large picture of its own, name it in `PARTS` at the top of the
script.
