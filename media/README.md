# Pictures and films

Here's what's in each folder, and which of it is real.

| Folder | What it is | Real or made? |
|---|---|---|
| the JPGs in this folder | photos of the one Guyght Phone: on the bench, its inside, its back, the Jeep its buttons came from | **real photos** |
| [photos/](photos/) | the finished device, its screen in use, its inside and its build, 2026-12-25 to 12-29 | **real photos**, cropped (below) |
| [filmed/](filmed/) | ten short silent films of the screen in use: the wand's light, Paint, Sand, Hubba's patterns, the compass, the knob (twice, once close enough to see it pop out) | **real footage** (below) |
| [screens/](screens/) | films and stills of the screen: every app, with the wand at work | **simulations** (below) |
| [models/](models/) | the case's printed parts drawn in 3D: pictures, turntables, the case standing on its flap, and a page to turn them yourself | **drawn from the printable files** in [../mech/](../mech/) (the standing one has a simulated screen laid in) |
| `try-it-window.png` | guyghtOS in its window on a computer, for [the page about trying it](../docs/try-it.md) | **a real screenshot**, taken in the Docker container that page describes |
| `wiring-guide.jpg` | a piece of [the wiring page](../Beagle/wiring-guide.html)'s drawing, for its card on the main page | a picture of the page |
| [apps/](apps/) | the older app pictures: a screenshot set into a photo of the device | a real screenshot in a real photo, put together |
| [timelapse/](timelapse/) | the build as a two-minute film, and its poster | **real footage** of the workbench |
| [make/](make/) | the scripts that make pictures: `render3d.py` draws the case, `real.py` cuts the photos and the filmed films from camera originals, [make/timelapse/](make/timelapse/) went through the bench camera's recordings for the build film. (The simulated films of the screen are made by [Beagle/sim/](../Beagle/sim/), beside the code they run.) | |

## The photos and films from a camera

`photos/` and `filmed/` came out of a phone's camera, and [make/real.py](make/real.py) made them from the
originals:

- **cropped** to the device and the hand that holds it;
- **a few things on the bench blurred;**
- **everything except the picture taken out,** which means where it was taken, the camera's notes and the sound
  (`python3 media/make/real.py --check` looks at every file for that);
- each film a few seconds out of a longer take, as `NAME.gif`, `NAME.mp4` and `NAME.png` like the simulated ones,
  and every frame of each looked at before it was put here.

The originals aren't in the repo and they have to stay out, because every one of them says where it was taken.
Camera files put anywhere under `media/` stay out of the web pages too, since those only take what git holds.

[docs/photos.md](../docs/photos.md) has all of them on one page.

## The films in screens/ are simulations

None of these came out of a camera. Each film in `screens/` is made from the device's own code:

1. the device's own tracking and light code is fed a made-up magnet moved along a path;
2. the device's own desktop, on a screen nobody sees, is played the result and filmed;
3. the picture is shown as LEDs, and the wand is drawn in where the magnet was.

The gap between the drawn stick's tip and its light is how high the wand is held, and when the tip is on the
light that's a touch. They aren't photographs, so the LEDs' real brightness and colour aren't in them.

Each film comes three ways: `NAME.gif` (what a page on GitHub plays), `NAME.mp4` (the same, smaller and
sharper, for the web pages) and `NAME.png` (one frame of it). A few apps only have a still.

The tools that make them are in [../Beagle/sim/](../Beagle/sim/), and
[docs/how-it-works.md](../docs/how-it-works.md#how-the-films-on-these-pages-are-made) walks through it.

## Where they are used

[The tour](../docs/tour.md) has every simulated film, with a filmed one or a photo beside it where there's one.
[The real one](../docs/photos.md) has everything from a camera. The photos are also in the
[README](../README.md), the [user guide](../docs/user-guide.md), [how it works](../docs/how-it-works.md) and the
build guides. The case's
pictures are in [docs/case.md](../docs/case.md).
